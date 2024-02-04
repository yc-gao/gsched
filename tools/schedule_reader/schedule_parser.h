#pragma once

#include <array>
#include <iostream>
#include <map>
#include <memory>
#include <vector>
namespace gsched {

namespace SchedAlgo {

const static int res_K = 3;
static const std::string Rstr[] = {"CPU", "GPU", "DLA"};

// A node is a pass describes dependencies, resources and runtime
struct Node;
struct Graph;
struct Parser;
struct Algo;

// info_file->parser->graph->algo->result->printer->running_info

// a list of counts for the number of each kind of resource needed
using ResNeed = std::array<int, res_K>;      // CPU, GPU, DLA
using ResMaintain = std::array<int, res_K>;  // res is marked an id

//
using Resource = std::vector<std::string>;
using ResContainer = std::array<Resource, res_K>;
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
  std::string hyperepochs = "others";
  int frame;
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
struct SchedResult {
  // using PassInfo = std::tuple<NodePtr, TimeType, ResContainer>;
  struct PassInfo {
    NodePtr node;
    TimeType start;
    ResContainer resource;
    std::vector<NodePtr> ex_depends;  // extra dependence for resource schedule
  };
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
  std::string Parse(SchedAlgo::SchedResult const& sched_result, int row);
  std::string ParseJson(SchedAlgo::SchedResult const& sched_result, int row);
  std::string ParseGsched(SchedAlgo::SchedResult const& sched_result);
};

class SchedAlgoParser {
 public:
  static void Trace(std::string filename, int row);
  static void LogMakespan(SchedAlgo::SchedResult const& result);
};

}  // namespace gsched