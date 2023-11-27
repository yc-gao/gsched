#pragma once

#include <vector>

namespace DataStruct {
struct UnionSet {
  int Get(int x) { return x == se[x] ? x : Get(se[x]); }
  void Merge(int u, int v) {
    u = Get(u);
    v = Get(v);
    if (u == v) return;
    se[v] = u;
  }
  void Init(int n) {
    se.resize(n);
    for (int i = 0; i < n; i++) {
      se[i] = i;
    }
  }
  std::vector<int> se;
};
}  // namespace DataStruct