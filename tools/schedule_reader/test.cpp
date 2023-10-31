#include "schedule_reader.h"
int main(int argc, const char *argv[]) {
  ScheduleReader reader("schedule.json");

  std::cout << "schedule name: " << reader.schedules_[0].name_ << std::endl;

  // list process
  for (auto &process : reader.schedules_[0].processes_) {
    std::cout << " process " << process.first << "'s passes: " << std::endl;
    for (auto &pass : process.second.passes_ptr_) {
      std::cout << "    pass name: " << pass.first;
      std::cout << " pass wcet: " << pass.second->wect_ << std::endl;
    }
  }
  std::cout << std::endl;

  // list resource
  for (auto &resource : reader.schedules_[0].resources_) {
    std::cout << "  SOC name: " << resource.first << std::endl;
    for (auto &type : resource.second) {
      if (type.first == ResourceType::CPU) {
        std::cout << "    Type: CPU" << std::endl;
      }
      else if (type.first == ResourceType::GPU) {
        std::cout << "    Type: GPU" << std::endl;
      }

      for (auto &rec : type.second) {
        std::cout << "      " << rec.name << std::endl;
      }
    }
  }
  std::cout << std::endl;

  // list epochs
  for (auto &epochs : reader.schedules_[0].hyperepoch_) {
    std::cout << "  epochs name: " << epochs.first << std::endl;
    std::cout << "    period: " << epochs.second.period_ << std::endl;
    for (auto &resources : epochs.second.resource_list_) {
      std::cout << "    SOC: " << resources.first << std::endl;
      for (auto &rec_name : resources.second) {
        std::cout << "      " << rec_name.name << std::endl;
      }
    }

    for (auto &epoch : epochs.second.epochs_ptr_) {
      std::cout << "    epoch name: " << epoch.first << std::endl;
      std::cout << "    epoch period: " << epoch.second->period_ << std::endl;
      std::cout << "    epoch frame: " << epoch.second->frame_ << std::endl;
      for (auto &pass : epoch.second->passes_) {
        std::cout << "        pass: " << pass.first << std::endl;
      }
    }
  }
  return 0;
}