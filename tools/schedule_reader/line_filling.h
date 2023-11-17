#pragma once

#include <array>
#include <unordered_map>

#include "schedule_parser.h"
namespace gsched {
namespace SchedAlgo {

class LineFilling {
 public:
  struct Params {
    Graph graph;
  };
  LineFilling(Params const& params);

  SchedResult Trace();

 private:
  enum Search_t {
    kNone,
    kEnd,  // end search
  };
  struct Range {
    TimeType l, r, p;  // node run in period: [l+k*p,r+k*p)
    int id;            // which node runs in this range
  };

  struct LineResContainer {
    // CPU0, CPU1 ...
    // GPU0, GPU1 ...
    // DLA0, DLA1 ...
    std::array<std::vector<std::vector<Range>>, res_K>
        res_used;  // some kind of resources
  };

  struct State {
    LineResContainer resource;
    int index;
  };

  Search_t Search(State const& state);
  State CompareState(State const& a, State const& b);
  std::vector<ResMaintain> EnumerateRes(State const& state, int u);
  State FillRes(State state, ResMaintain res, TimeType &start, int u);
  void ReleaseRes(State state, ResMaintain res, int u);
  bool CheckRes(State state, ResMaintain res, TimeType start, int u);
  bool Cross(Range const& a, Range const& b);

  std::unordered_map<NodePtr, TimeType> start_time;
  TimeType GetStartTime(int u);

  std::vector<NodePtr> nodes_;

  State best_state_;
  ResMaintain res_main_;
};

}  // namespace SchedAlgo
}  // namespace gsched