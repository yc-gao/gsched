#include <fstream>
#include <iostream>

#include "schedule_parser.h"
using namespace gsched;

int main(int argc, char** argv) {
  Printer printer;
  SchedAlgo::Algo algo;
  SchedAlgo::Parser parser;
  if (argc <= 1) {
    std::cout << "a json file is needed";
    exit(-1);
  }
  std::string filename(argv[1]);
  SchedAlgo::Graph graph = parser.Parse(filename);
  SchedAlgo::Checker checker;
  if (checker.CheckCycle(graph)) {
    std::cout << "directed-cycle in graph" << std::endl;
    exit(-1);
  }

  std::string adj_matrix = "adj_matrix.bin";

  int n = graph.nodes.size();
  std::cout << "number of nodes: " << n << std::endl;
  std::map<SchedAlgo::NodePtr, int> node_index;
  for (int i = 0; i < n; i++) {
    node_index[graph.nodes[i]] = i;
  }
  int M[n][n] = {0};
  for (int u = 0; u < n; u++) {
    auto node = graph.nodes[u];
    for (auto vp : node->successor) {
      int v = node_index[vp];
      M[u][v] = 1;
    }
  }
  std::ofstream fout(adj_matrix);
  if (!fout.is_open()) {
    std::cout << adj_matrix << " is not opened" << std::endl;
    exit(-1);
  }
  fout.write((const char*)M, n * n * sizeof(int));

  // for (int k = 0; k < n; k++) {
  //   for (int i = 0; i < n; i++) {
  //     for (int j = 0; j < n; j++) {
  //       M[i][j] |= M[i][k] & M[k][j];
  //     }
  //   }
  // }
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < n; j++) {
      if (!M[i][j]) continue;
      std::cout << graph.nodes[i]->pass_name << "(" << graph.nodes[i]->period
                << ") ---> " << graph.nodes[j]->pass_name << "("
                << graph.nodes[j]->period << ")" << std::endl;
    }
  }
  std::cout << "finished" << std::endl;
  for (int i = 0; i < n; i++) {
    std::cout << i << " : \"" << graph.nodes[i]->pass_name << "\","
              << std::endl;
  }
  return 0;
}