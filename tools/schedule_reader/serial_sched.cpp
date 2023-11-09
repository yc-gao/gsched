#include "serial_sched.h"

#include <queue>

#include "common.h"
namespace gsched {

namespace SchedAlgo {

std::vector<std::vector<NodePtr>> SplitBlock::CommonSplit(Graph const& graph) {
  std::map<NodePtr, int> node_index;
  DataStruct::UnionSet set;
  int n = graph.nodes.size();
  for (int i = 0; i < n; i++) {
    node_index[graph.nodes[i]] = i;
  }
  set.Init(n);
  for (int u = 0; u < n; u++) {
    auto node = graph.nodes[u];
    for (auto vp : node->successor) {
      int v = node_index[vp];
      set.Merge(u, v);
    }
  }
  std::map<int, std::vector<NodePtr>> node_blocks;
  for (int i = 0; i < n; i++) {
    int j = set.Get(i);
    node_blocks[j].push_back(graph.nodes[i]);
  }
  std::vector<std::vector<NodePtr>> blocks;
  for (auto& vec : node_blocks) {
    blocks.emplace_back(vec.second.begin(), vec.second.end());
  }
  return blocks;
}

std::vector<std::vector<NodePtr>> TopoSort::Sort(
    std::vector<std::vector<NodePtr>> const& blocks) {
  std::vector<std::vector<NodePtr>> result;
  for (auto const& vec : blocks) {
    // here change sort strategy
    result.push_back(CommonSortBlock(vec));
  }
  return result;
}

std::vector<NodePtr> TopoSort::CommonSortBlock(
    std::vector<NodePtr> const& nodes) {
  std::map<NodePtr, int> node_index;
  int n = nodes.size();
  for (int i = 0; i < n; i++) {
    node_index[nodes[i]] = i;
  }
  std::vector<std::vector<int>> g(n);
  std::vector<int> deg(n, 0);
  for (int u = 0; u < n; u++) {
    auto node = nodes[u];
    for (auto vp : node->successor) {
      int v = node_index[vp];
      g[u].push_back(v);
      deg[v]++;
    }
  }
  std::queue<int> q;
  for (int i = 0; i < n; i++) {
    if (deg[i] == 0) q.push(i);
  }
  std::vector<NodePtr> result;
  while (!q.empty()) {
    int u = q.front();
    q.pop();
    result.push_back(nodes[u]);
    for (int v : g[u]) {
      deg[v]--;
      if (deg[v] == 0) {
        q.push(v);
      }
    }
  }
  return result;
}

SchedResult ArrangePass::CommonArrange(
    std::vector<std::vector<NodePtr>> const& lines, Graph const& graph) {
  SchedResult result;
  // hard code here
  int SOC = lines[0][0]->SOC;
  Resource cpu_res = std::get<0>(graph.resources[SOC]);
  int cnt = 0;
  for (auto const& vec : lines) {
    TimeType cur_time = 0;
    std::map<TimeType, std::string> cpu;
    for (auto node : vec) {
      TimeType l = cur_time;
      TimeType r = cur_time + node->time;
      TimeType period = node->period;
      if (l / period != r / period) {
        cur_time = r / period * period;
      }
      if (cpu.count(cur_time / period) == 0) {
        cpu[cur_time / period] = cpu_res.back();
        cpu_res.pop_back();

      }
      ResContainer res;
      std::get<0>(res).push_back(cpu[cur_time / period]);
      result.pass_info.push_back({node, cur_time, res});
      cur_time += node->time;
    }
    cnt++;
  }
  return result;
}

}  // namespace SchedAlgo
}  // namespace gsched