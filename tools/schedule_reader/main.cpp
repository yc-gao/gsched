#include <iostream>

#include "schedule_parser.h"

int main(int argc, char** argv) {
  int row = std::stoi(argv[3]);
  gsched::SchedAlgoParser::Trace(argv[1], argv[2], row);
}