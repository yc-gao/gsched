#include "schedule_reader.h"
int main(int argc, const char *argv[]) {
  ScheduleReader reader("schedule.json");

  std::cout << "schedule name: " << reader.schedules_[0].name_ << std::endl;
  for (auto &process : reader.schedules_[0].processes_) {
    std::cout << " process " << process.first << "'s passes: " << std::endl;
    for (auto &pass : process.second.passes_ptr_) {
      std::cout << "    pass name: " << pass.first;
      std::cout << " pass wcet: " << pass.second->wect_ << std::endl;
    }
  }

  for (auto &resource : reader.schedules_[0].resources_) {
    // also can enumerate resources
  }
  return 0;
}