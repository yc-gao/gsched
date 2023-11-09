#pragma once

#include "schedule_parser.h"

namespace gsched {

namespace SchedAlgo {

// Firstly, we split the whole graph into multi-block according to dependence.
// Obviously, the [period] of passes in a same block must be the same.

// For each block, we are to find a topological sort of passes,
// list of all the passes into a serial line,
// split this serial line into multi-lines which are [period] long.

//---------------------------------------------------------------------------------------

// Graph ---> vector<vector<nodes>>
struct SplitBlock;

// sort pass into a serial order by some strategies

// vector<vector<nodes>> ---> vector<vector<nodes>>
struct TopoSort;

// For a topological sort, pass across a point which is a multiple of [period]
// shall be delay. We are to dipatch resource and launch time here

// vector<vector<nodes>> ---> SchedResult
struct ArrangePass;

// generate result,  periodly launch

// SchedResult ---> log
struct ResultGenerate;

struct SplitBlock {
  std::vector<std::vector<NodePtr>> CommonSplit(Graph const& graph);
};

struct TopoSort {
  std::vector<std::vector<NodePtr>> Sort(
      std::vector<std::vector<NodePtr>> const& blocks);

  std::vector<NodePtr> CommonSortBlock(std::vector<NodePtr> const& nodes);
};

struct ArrangePass {
  SchedResult CommonArrange(std::vector<std::vector<NodePtr>> const& lines,
                            Graph const& graph);
};

}  // namespace SchedAlgo

}  // namespace gsched