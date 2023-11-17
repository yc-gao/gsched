#include "schedule_parser.h"

#include <iomanip>
#include <queue>
#include <set>

#include "line_filling.h"
#include "schedule_reader.h"
#include "serial_sched.h"

namespace gsched {
namespace SchedAlgo {

Graph Parser::Parse(std::string filename) {
  ScheduleReader reader(filename);
  auto& schedule = reader.schedules_[0];
  Graph graph;
  // 1.SOC
  std::unordered_map<std::string, int> SOC_index;
  {
    int cnt = 0;
    for (auto& res : schedule.resources_) {
      SOC_index[res.first] = cnt++;
    }
    graph.resources.resize(cnt);
    for (auto& res : schedule.resources_) {
      graph.res_set_name.push_back(res.first);
      for (auto& type : res.second) {
        for (auto& rec : type.second) {
          auto& re = graph.resources[SOC_index[res.first]];
          re[int(type.first)].push_back(rec.name);
        }
      }
    }
  }
  // 2. Node(pass , dependence, time)
  std::unordered_map<std::string, int> Pro_index;
  std::unordered_map<std::string, NodePtr> node_map;
  {
    int cnt = 0;
    // 1. new node
    for (auto& pro : schedule.processes_) {
      Pro_index[pro.first] = cnt++;
      for (auto& pass : pro.second.passes_ptr_) {
        auto pass_ptr = pass.second;
        NodePtr node(new Node());

        node->time = pass_ptr->wect_;
        node->pass_name = pass.first;
        node->process_name = pro.first;
        node->SOC = SOC_index[pro.second.SOC_name_];
        node->period = schedule.epochs_period_[pass_ptr->epochs_name_];

        node_map[pass.first] = node;
        graph.nodes.push_back(node);
        // resource
        auto& need = node->need;
        for (auto& re : pass_ptr->resources_) {
          need[int(re)]++;
        }
      }
    }

    // 2. dependence
    for (auto& pro : schedule.processes_) {
      for (auto& pass : pro.second.passes_ptr_) {
        auto pass_ptr = pass.second;
        auto u = node_map[pass.first];
        for (auto ptr : pass.second->dependencies_) {
          auto v = node_map[ptr->pass_name_];
          u->predecessor.push_back(v);
          v->successor.push_back(u);
        }
      }
    }
  }

  // 3.pass hyper epoch
  for (auto& epochs : schedule.hyperepoch_) {
    auto name = epochs.first;
    graph.epoch_period.push_back(
        Graph::EpochPeriod({name, (TimeType)epochs.second.period_}));
    for (auto& ep : epochs.second.epochs_ptr_) {
      for (auto& pass : ep.second->passes_) {
        auto node = node_map[pass.second.pass_name_];
        node->hyperepochs = name;
      }
    }
  }
  return graph;
}

SchedResult Algo::Parse(Graph const& graph) {
  using Vi = std::vector<int>;
  using Vii = std::vector<Vi>;
  using QNode = std::pair<TimeType, int>;
  using SmallHeap =
      std::priority_queue<QNode, std::vector<QNode>, std::greater<QNode>>;
  int n = graph.nodes.size();
  Vii g(n);
  Vi deg(n, 0);

  std::unordered_map<NodePtr, int> node_index;
  for (int i = 0; i < n; i++) {
    node_index[graph.nodes[i]] = i;
  }
  for (int i = 0; i < n; i++) {
    auto u = graph.nodes[i];
    for (auto v : u->successor) {
      // std::cout << u->pass_name << " ---> " << v->pass_name << ' ' <<
      // u->period
      //           << ':' << v->period << std::endl;
      deg[node_index[v]]++;
      g[i].push_back(node_index[v]);
    }
  }

  SchedResult result;
  SmallHeap finish_queue;
  SmallHeap ready_queue;
  auto EvaluateFunc = [&](NodePtr node) {
    float eval = 0;
    auto need = node->need;
    eval += node->time / std::get<(int)ResourceType::CPU>(need);
    return eval;
  };

  for (int i = 0; i < n; i++) {
    if (deg[i] != 0) continue;
    ready_queue.push(QNode(EvaluateFunc(graph.nodes[i]), i));
  }

  auto all_res = graph.resources;
  auto cpu = std::get<0>(all_res[1]);

  Resource cpu_history[2];
  int max_cpu[2] = {0};
  auto GetCpuSetId = [](TimeType period) {
    if (period == 1e8) return 0;
    return 1;
  };

  auto GetResource = [&](NodePtr node, int SOC) {
    ResNeed need = node->need;
    ResContainer get_res;
    // std::cout << "need: " << std::get<0>(need) << ' ' << SOC << std::endl;
    auto& resource = all_res[SOC];
    int need_cpu = std::get<0>(need);
    auto& res_cpu = std::get<0>(resource);
    auto& self_cpu = cpu_history[GetCpuSetId(node->period)];
    while (need_cpu && !self_cpu.empty()) {
      std::get<0>(get_res).push_back(self_cpu.back());
      self_cpu.pop_back();
      need_cpu--;
    }
    while (need_cpu) {
      if (res_cpu.empty()) {
        std::cout << "resource error" << std::endl;
        exit(-1);
      }
      std::get<0>(get_res).push_back(res_cpu.back());
      res_cpu.pop_back();
      need_cpu--;
    }
    return get_res;
  };

  auto EnoughResource = [&](NodePtr node, int SOC) {
    ResNeed need = node->need;
    auto& resource = all_res[SOC];
    int need_cpu = std::get<0>(need);
    auto& self_cpu = cpu_history[GetCpuSetId(node->period)];

    // std::cout << "EnoughResource: " << need_cpu << ' '
    //           << std::get<0>(resource).size() << std::endl;
    return need_cpu <= std::get<0>(resource).size() + self_cpu.size();
  };

  std::function<void(NodePtr, ResContainer, int)> ReleaseResource =
      [&](NodePtr node, ResContainer res, int SOC) -> void {
    auto& res_cpu = std::get<0>(res);
    int cpu_id = GetCpuSetId(node->period);
    auto& self_cpu = cpu_history[cpu_id];
    for (auto& x : res_cpu) {
      self_cpu.emplace_back(x);
    }
    max_cpu[cpu_id] = std::max(max_cpu[cpu_id], (int)self_cpu.size());
  };
  TimeType cur_time = 0;
  std::vector<ResContainer> res_list(n);

  std::set<std::string> cpu_set;

  while (!ready_queue.empty() || !finish_queue.empty()) {
    // release source
    while (!finish_queue.empty() &&
           (finish_queue.top().first <= cur_time || ready_queue.empty())) {
      int u = finish_queue.top().second;
      cur_time = std::max(cur_time, finish_queue.top().first);
      auto res = res_list[u];
      finish_queue.pop();
      // std::cout << "pop a finish queue" << std::endl;
      auto node = graph.nodes[u];
      ReleaseResource(node, res, node->SOC);
      for (auto v : g[u]) {
        deg[v]--;
        if (deg[v] == 0) {
          // std::cout << "ready queue push1: " << graph.nodes[v]->pass_name
          //           << std::endl;
          ready_queue.push({EvaluateFunc(graph.nodes[v]), v});
        }
      }
    }
    if (ready_queue.empty()) continue;
    int u = ready_queue.top().second;
    ready_queue.pop();
    // std::cout << "ready queue size: " << ready_queue.size() << std::endl;
    auto node = graph.nodes[u];
    while (!finish_queue.empty() && !EnoughResource(node, node->SOC)) {
      int v = finish_queue.top().second;
      cur_time = std::max(cur_time, finish_queue.top().first);
      auto res = res_list[v];
      finish_queue.pop();
      auto node = graph.nodes[v];
      ReleaseResource(node, res, graph.nodes[v]->SOC);
      for (auto w : g[v]) {
        deg[w]--;
        if (deg[w] == 0) {
          // std::cout << "ready queue push2: " << graph.nodes[w]->pass_name
          //           << std::endl;
          ready_queue.push({EvaluateFunc(graph.nodes[w]), w});
        }
      }
    }
    if (!EnoughResource(node, node->SOC)) {
      std::cout << "not enough resource" << std::endl;
      exit(-1);
    }
    auto res = GetResource(node, node->SOC);
    res_list[u] = res;
    // std::cout << "node period: " << node->period << std::endl;
    if (node->period == 2e7) {
      auto cpu_res = std::get<0>(res);
      for (auto x : cpu_res) cpu_set.insert(x);
    }
    // std::cout << "add a pass info: " << node->pass_name << std::endl;
    finish_queue.push({cur_time + node->time, u});
    result.pass_info.push_back({node, cur_time, res});
    auto& period = result.period[node->period];
    period = std::max(period, cur_time);
  }
  // std::cout << "cpu num for 100ms period: " << cpu_set.size() << std::endl;
  // std::cout << "max: " << max_cpu[0] << ' ' << max_cpu[1] << std::endl;
  return result;
}

bool Checker::CheckCycle(Graph const& graph) {
  std::unordered_map<NodePtr, int> node_index;
  int n = graph.nodes.size();
  for (int i = 0; i < n; i++) {
    node_index[graph.nodes[i]] = i;
  }

  Vii g(n);
  Vi deg(n, 0);
  for (int u = 0; u < n; u++) {
    auto node = graph.nodes[u];
    for (auto vp : node->successor) {
      int v = node_index[vp];
      g[u].push_back(v);
      deg[v]++;
    }
  }
  std::queue<int> q;
  for (int i = 0; i < n; i++) {
    if (!deg[i]) q.push(i);
  }
  int cnt = 0;
  while (!q.empty()) {
    int u = q.front();
    q.pop();
    cnt++;
    for (int v : g[u]) {
      deg[v]--;
      if (deg[v] == 0) {
        q.push(v);
      }
    }
  }
  return cnt != n;
}

}  // namespace SchedAlgo

std::string Printer::Parse(SchedAlgo::SchedResult const& sched_result,
                           int row) {
  using namespace SchedAlgo;
  std::string result;
  using QNode = std::pair<TimeType, int>;
  std::priority_queue<QNode, std::vector<QNode>, std::greater<QNode>> Q;

  std::function<std::string(std::string)> ReplaceFormat =
      [](std::string s) -> std::string {
    return s;
    // s = std::string(s.begin() + 3, s.end());
    // return "core-" + s;
  };

  int n = sched_result.pass_info.size();
  for (int i = 0; i < n; i++) {
    auto info = sched_result.pass_info[i];
    auto node = info.node;
    Q.push({info.start, i});
    // std::cout << "cur time: " << std::get<1>(info) << ' ' << node->period <<
    // ' '
    //           << node->pass_name << std::endl;
  }

  int cnt = 0;
  while (1) {
    if (cnt++ >= row) break;
    int u = Q.top().second;
    TimeType cur = Q.top().first;
    Q.pop();
    auto info = sched_result.pass_info[u];
    {
      auto node = info.node;
      auto& resource = info.resource;
      for (int j = 0; j < res_K; j++) {
        if (resource[j].empty()) continue;
        result += node->pass_name + "," + std::to_string(cur) + "," +
                  std::to_string(node->time) + "," +
                  ReplaceFormat(resource[j][0]) + "\n";
      }
      // cur += sched_result.period.at(node->period);
      cur += node->period;
    }
    Q.push(QNode{cur, u});
  }

  return result;
}

void SchedAlgoParser::LogMakespan(SchedAlgo::SchedResult const& result) {
  using SchedAlgo::TimeType;
  std::map<std::string, TimeType> hyper_end;
  std::map<std::string, TimeType> hyper_start;
  std::set<std::string> hyper_set;
  for (auto const& re : result.pass_info) {
    auto node = re.node;
    auto start = re.start;
    auto hyperepoch = node->hyperepochs;
    hyper_set.insert(hyperepoch);
    hyper_end[hyperepoch] = std::max(hyper_end[hyperepoch], start + node->time);
    if (hyper_start.count(hyperepoch) == 0) {
      hyper_start[hyperepoch] = start;
    } else {
      hyper_start[hyperepoch] = std::min(hyper_start[hyperepoch], start);
    }
  }
  std::cout << std::setw(10) << "hyperepoch | max_end(ms)-min_start(ms)"
            << std::endl;
  for (auto hyper : hyper_set) {
    std::cout << std::setw(10) << hyper << "       "
              << (hyper_end[hyper] - hyper_start[hyper]) / 1e6 << std::endl;
  }
}

void SchedAlgoParser::Trace(std::string filename, std::string out_file,
                            int row) {
  Printer printer;
  SchedAlgo::Parser parser;
  SchedAlgo::Graph graph = parser.Parse(filename);
  SchedAlgo::Checker checker;
  if (checker.CheckCycle(graph)) {
    std::cout << "directed-cycle in graph" << std::endl;
    exit(-1);
  }

  SchedAlgo::SchedResult result;

  if (false) {
    SchedAlgo::SplitBlock split_block;
    auto blocks = split_block.CommonSplit(graph);
    SchedAlgo::TopoSort topo_sort;
    blocks = topo_sort.Sort(blocks);
    SchedAlgo::ArrangePass arrange_pass;
    result = arrange_pass.CommonArrange(blocks, graph);
  }
  if (true) {
    SchedAlgo::LineFilling line_filling({graph});
    result = line_filling.Trace();
  }
  // log for makespan check
  LogMakespan(result);
  auto str = printer.Parse(result, row);
  std::ofstream fout(out_file);
  if (!fout.is_open()) {
    std::cout << "Can not open " << out_file << std::endl;
    exit(-1);
  }
  fout << str;
  fout.close();
}

}  // namespace gsched