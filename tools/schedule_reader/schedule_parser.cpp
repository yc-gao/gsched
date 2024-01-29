#include "schedule_parser.h"

#include <iomanip>
#include <queue>
#include <set>

#include "line_filling.h"
#include "schedule_reader.h"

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
        node->frame = schedule.epochs_frame_[pass_ptr->epochs_name_];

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
        node->hyperepochs = ep.second->epoch_name_;
      }
    }
  }
  return graph;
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
      [](std::string s) -> std::string { return s; };

  int n = sched_result.pass_info.size();
  for (int i = 0; i < n; i++) {
    auto info = sched_result.pass_info[i];
    auto node = info.node;
    Q.push({info.start, i});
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
      cur += node->period;
    }
    Q.push(QNode{cur, u});
  }

  return result;
}

std::string Printer::ParseJson(SchedAlgo::SchedResult const& sched_result,
                               int row) {
  using namespace SchedAlgo;
  std::string result;
  using QNode = std::pair<TimeType, int>;
  std::priority_queue<QNode, std::vector<QNode>, std::greater<QNode>> Q;
  std::function<std::string(std::string)> ReplaceFormat =
      [](std::string s) -> std::string { return s; };

  struct JsonData {
    std::string name;
    TimeType start;
    TimeType duration;
    std::string resource;
    std::vector<int> flow_id;
  };

  std::vector<JsonData> json_datas;

  std::vector<std::string> json_names;
  std::string json_type = "profile";
  std::set<std::string> json_labels;
  int n = sched_result.pass_info.size();
  for (int i = 0; i < n; i++) {
    auto info = sched_result.pass_info[i];
    auto node = info.node;
    json_names.push_back(node->pass_name);
    Q.push({info.start, i});
  }
  int cnt = 0;
  int flow_id = 0;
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
        JsonData data({node->pass_name,
                       cur,
                       node->time,
                       ReplaceFormat(resource[j][0]),
                       {}});
        json_labels.insert(data.resource);
        // get the really predecessor
        for (auto p : node->predecessor) {
          auto riter = json_datas.rbegin();
          for (; riter != json_datas.rend(); riter++) {
            if (riter->name == p->pass_name &&
                riter->start + riter->duration <= cur) {
              break;
            }
          }
          riter->flow_id.push_back(flow_id);
          data.flow_id.push_back(flow_id);
          flow_id++;
        }
        json_datas.push_back(data);
      }
      cur += node->period;
    }
    Q.push(QNode{cur, u});
  }

  json Doc;
  Doc["type"] = json_type;
  Doc["names"] = json_names;
  Doc["labels"] = json_labels;

  for (auto& data : json_datas) {
    json jd = {data.name, data.start, data.duration, data.resource,
               data.flow_id};
    Doc["data"].push_back(jd);
  }

  return Doc.dump();
}

std::string Printer::ParseGsched(SchedAlgo::SchedResult const& sched_result) {
  json Doc;

  json json_res;
  for (auto& info : sched_result.pass_info) {
    auto& resource = info.resource;
    for (int j = 0; j < SchedAlgo::res_K; j++) {
      if (resource[j].empty()) continue;
      auto s = resource[j][0];
      s = s.substr(3, s.size());
      json_res[info.node->pass_name][SchedAlgo::Rstr[j]].push_back(s);
    }
  }

  Doc["resources"] = json_res;

  json epochs;
  for (auto& info : sched_result.pass_info) {
    json node;
    node["node"] = info.node->pass_name;
    node["frame"] = info.node->frame;
    node["wcet"] = info.node->time;
    std::set<std::string> deps;
    for (auto p : info.node->predecessor) {
      deps.insert(p->pass_name);
    }
    for (auto p : info.ex_depends) {
      deps.insert(p->pass_name);
    }
    node["deps"] = deps;
    epochs.push_back(node);
  }

  Doc["pipelines"]["main"]["epochs"] = epochs;

  return Doc.dump();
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
  std::cout << "epochs_name: max_end-min_start" << std::endl;
  for (auto hyper : hyper_set) {
    std::cout << hyper << ": " << (hyper_end[hyper] - hyper_start[hyper]) / 1e6
              << "ms" << std::endl;
  }
}

void SchedAlgoParser::Trace(std::string filename, int row) {
  Printer printer;
  SchedAlgo::Parser parser;
  SchedAlgo::Graph graph = parser.Parse(filename);
  SchedAlgo::Checker checker;
  if (checker.CheckCycle(graph)) {
    std::cout << "directed-cycle in graph" << std::endl;
    exit(-1);
  }

  SchedAlgo::SchedResult result;

  SchedAlgo::LineFilling line_filling({graph});
  result = line_filling.Trace();

  // log for makespan check
  LogMakespan(result);
  {  // for gsched
    auto gsched = printer.ParseGsched(result);
    std::ofstream fout("gsched.json");
    fout << gsched;
    fout.close();
  }

  {  // visualize
    auto str = printer.ParseJson(result, row);
    std::ofstream fout("visual.json");
    fout << str;
    fout.close();
  }
}

}  // namespace gsched