#include "line_filling.h"

#include <queue>
namespace gsched {
namespace SchedAlgo {

LineFilling::LineFilling(LineFilling::Params const& params) {
  auto nodes = params.graph.nodes;
  int n = nodes.size();
  Vii G(n);
  Vi deg(n, 0);
  std::map<NodePtr, int> node_index;
  for (int i = 0; i < n; i++) {
    node_index[nodes[i]] = i;
  }
  for (int i = 0; i < n; i++) {
    auto u = nodes[i];
    for (auto v : u->successor) {
      deg[node_index[v]]++;
      G[i].push_back(node_index[v]);
    }
  }
  std::queue<int> Q;
  for (int u = 0; u < n; u++) {
    if (deg[u] == 0) Q.push(u);
  }
  while (!Q.empty()) {
    auto u = Q.front();
    Q.pop();
    nodes_.push_back(nodes[u]);
    for (auto v : G[u]) {
      deg[v]--;
      if (deg[v] == 0) {
        Q.push(v);
      }
    }
  }

  State state;
  state.index = 0;

  int SOC = nodes_[0]->SOC;
  auto& resource = params.graph.resources[SOC];
  for (int k = 0; k < res_K; k++) {
    res_main_[k] = resource[k].size();
    auto& res = state.resource.res_used[k];
    res.resize(resource[k].size());
  }

  auto re = Search(state);
}

LineFilling::State LineFilling::CompareState(State const& a, State const& b) {
  return b;
}

// till now, a core only contains same period pass
std::vector<ResMaintain> LineFilling::EnumerateRes(State const& state, int u) {
  auto node = nodes_[u];
  auto need = node->need;
  std::vector<ResMaintain> result;
  int size = 1;
  for (int i = 0; i < res_K; i++) {
    if (res_main_[i] == 0) continue;
    if (need[i]) size *= res_main_[i];
  }
  // reduce into masked state here
  for (int i = 0; i < size; i++) {
    ResMaintain res;
    int x = i;
    for (int j = res_K - 1; j >= 0; j--) {
      if (need[j] && res_main_[j]) {
        res[j] = x % res_main_[j];
        x /= res_main_[j];
      } else {
        res[j] = -1;
      }
    }
    bool flag = true;
    // only runs in same period
    for (int j = 0; j < res_K; j++) {
      if (res[j] == -1) continue;
      // if is not used by any pass
      if (state.resource.res_used[j][res[j]].empty()) continue;
      auto range = state.resource.res_used[j][res[j]].back();
      if (nodes_.at(range.id)->period != node->period) {
        flag = false;
        break;
      }
    }
    if (flag) {
      result.push_back(res);
    }
  }
  return result;
}

bool LineFilling::Cross(LineFilling::Range const& a,
                        LineFilling::Range const& b) {
  return false;
}

TimeType LineFilling::GetStartTime(int u) {
  auto node = nodes_[u];
  TimeType max_time = 0;
  for (auto p : node->predecessor) {
    max_time = std::max(max_time, start_time[p] + p->time);
  }
  return max_time;
}

//

bool LineFilling::CheckRes(State state, ResMaintain res, TimeType start,
                           int u) {
  auto node = nodes_[u];
  auto time = node->time;
  for (int k = 0; k < res_K; k++) {
    if (res[k] == -1) continue;
    auto const& Rs = state.resource.res_used[k][res[k]];
    if (Rs.empty()) continue;
    auto back = Rs.back();
    start = std::max(start, back.r);
  }
  for (int k = 0; k < res_K; k++) {
    if (res[k] == -1) continue;
    auto const& Rs = state.resource.res_used[k][res[k]];
    if (Rs.empty()) continue;
    auto front = Rs.front();
    auto r = start + time;
    auto limit = front.l + front.p;
    if (r > limit) return false;
  }
  return true;
}

LineFilling::State LineFilling::FillRes(State state, ResMaintain res,
                                        TimeType& start, int u) {
  auto node = nodes_[u];
  auto time = node->time;
  for (int k = 0; k < res_K; k++) {
    if (res[k] == -1) continue;
    auto const& Rs = state.resource.res_used[k][res[k]];
    if (Rs.empty()) continue;
    auto back = Rs.back();
    start = std::max(start, back.r);
  }
  for (int k = 0; k < res_K; k++) {
    if (res[k] == -1) continue;
    auto& Rs = state.resource.res_used[k][res[k]];
    TimeType l = start;
    auto r = l + time;
    Rs.push_back({l, r, node->period, u});
  }
  return state;
}

void LineFilling::ReleaseRes(State state, ResMaintain res, int u) {
  for (int k = 0; k < res_K; k++) {
    if (res[k] == -1) continue;
    auto& Rs = state.resource.res_used[k][res[k]];
    // this res must be the last res
    Rs.pop_back();
  }
}

LineFilling::Search_t LineFilling::Search(LineFilling::State const& state) {
  if (state.index == nodes_.size()) {
    best_state_ = CompareState(best_state_, state);

    // return kNone;
    return kEnd;
  }
  auto node = nodes_[state.index];
  {  // enumerate this node's res dispatch
    auto enum_res = EnumerateRes(state, state.index);
    for (auto const& res : enum_res) {
      auto start = GetStartTime(state.index);
      start_time[node] = start;
      if (CheckRes(state, res, start, state.index) == false) continue;
      auto new_state = FillRes(state, res, start_time[node], state.index);
      new_state.index++;
      auto flag = Search(new_state);
      if (flag == Search_t::kEnd) return flag;
      ReleaseRes(state, res, state.index);
    }
  }
  return kNone;
}

SchedResult LineFilling::Trace() {
  SchedResult result;
  std::map<int, ResContainer> node_res;
  for (int k = 0; k < res_K; k++) {
    // category
    auto& res_used = best_state_.resource.res_used[k];
    for (int i = 0; i < (int)res_used.size(); i++) {
      // res id
      auto& res = res_used[i];
      for (auto& R : res) {
        // what pass runs here
        node_res[R.id][k].push_back(Rstr[k] + std::to_string(i));
      }
    }
  }

  std::map<NodePtr, int> node_index;
  for (int k = 0; k < res_K; k++) {
    // category
    auto& res_used = best_state_.resource.res_used[k];
    for (int i = 0; i < (int)res_used.size(); i++) {
      // res id
      auto& res = res_used[i];
      NodePtr pre_node = nullptr;
      for (auto& R : res) {
        // what pass runs here
        auto node = nodes_[R.id];
        if (node_index.count(node) == 0) {
          node_index[node] = result.pass_info.size();
          result.pass_info.push_back({node, R.l, {}});
        }
        auto& res = result.pass_info[node_index[node]];
        if (pre_node != nullptr) {
          res.ex_depends.push_back(pre_node);
        }
        for (auto x : node_res[R.id][k]) {
          res.resource[k].push_back(x);
        }
        pre_node = node;
      }
    }
  }
  return result;
}

}  // namespace SchedAlgo
}  // namespace gsched