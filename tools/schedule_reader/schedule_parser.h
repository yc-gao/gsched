#pragma once

#include <iostream>
#include <memory>
#include <vector>
#include <map>

namespace gsched {

namespace SchedAlgo {

// A node is a pass describes dependencies, resources and runtime
struct Node;
struct Graph;
struct Parser;
struct Algo;

// info_file->parser->graph->algo->result->printer->running_info

// a list of counts for the number of each kind of resource needed
using ResNeed = std::tuple<int>;  // CPU, GPU, DLA
//
using Resource = std::vector<std::string>;
using ResContainer = std::tuple<Resource>;
using NodePtr = std::shared_ptr<Node>;
using TimeType = int64_t;
struct SchedResult;
struct Printer;

struct Node {
  ResNeed need;
  TimeType time;
  std::vector<NodePtr> predecessor;
  std::vector<NodePtr> successor;
  // resource set
  int SOC;  // node has unique SOC
  std::string pass_name;
  std::string process_name;
  TimeType period;
};
struct Graph {
  std::vector<NodePtr> nodes;
  std::vector<ResContainer> resources;
  std::vector<std::string> res_set_name;
  struct EpochPeriod {
    std::string epoch_name;
    TimeType period;
  };
  std::vector<EpochPeriod> epoch_period;
};
struct Parser {
  Graph Parse(std::string filename);
};
struct Algo {
  SchedResult Parse(Graph const& graph);
};
struct SchedResult {
  using PassInfo = std::tuple<NodePtr, TimeType, ResContainer>;
  std::vector<PassInfo> pass_info;
  std::map<TimeType, TimeType> period;
};
using Vi = std::vector<int>;
using Vii = std::vector<Vi>;
struct Checker {
  bool CheckCycle(Graph const& graph);
};
}  // namespace SchedAlgo
struct Printer {
  std::string Parse(SchedAlgo::SchedResult const& sched_result,int row);
};

class SchedAlgoParser {
 public:
  static void Trace(std::string filename, int row);
};

}  // namespace gsched