#include <nlohmann/json.hpp>
using json = nlohmann::json;

#include <fstream>
#include <iostream>
#include <unordered_map>

enum class ResourceType {
  CPU = 0,
  GPU = 1,
  DLA = 2,
};

struct Resource {
  static std::string GetResourceTypeString(ResourceType type) {
    if (type == ResourceType::CPU) return "CPU";
    if (type == ResourceType::GPU) return "GPU";
    if (type == ResourceType::DLA) return "DLA";
    std::cout << "unsupport ResourceType:" << (int)type << std::endl;
    exit(-1);
  }
  ResourceType type;
  std::string name;
};

class Process;

class Pass {
public:
  Pass() = default;
  Pass(std::string name) : pass_name_(name) {};
  std::string pass_name_;
  std::vector<ResourceType> resources_;
  std::vector<Pass *> dependencies_;
  int64_t wect_;
  Process *father_process_;
  int64_t period_;
  std::string epochs_name_;
};

class Epoch {
public:
  Epoch() = default;
  Epoch(std::string name) : epoch_name_(name) {};
  std::string epoch_name_;
  std::unordered_map<std::string, Pass> passes_;
  size_t period_;
  size_t frame_;
};

class Epochs {
public:
  Epochs() = default;
  Epochs(std::string name) : name_(name) {};
  std::unordered_map<std::string, Epoch *> epochs_ptr_;
  std::unordered_map<std::string, std::vector<Resource>> resource_list_;
  std::string name_;
  size_t period_;
};
class Process {
public:
  Process() = default;
  Process(std::string name) : process_name_(name) {};
  std::string process_name_;
  std::unordered_map<std::string, Epoch> epochs_;
  std::unordered_map<std::string, Pass *> passes_ptr_;
  std::string SOC_name_;
};

class Schedule {
public:
  int64_t ParseTime(std::string time_string) {
    double number = 0;
    std::string unit;

    std::istringstream iss(time_string);
    iss >> number;
    iss >> unit;

    if (unit == "s") {
      number *= 1000000000;
    }
    else if (unit == "us") {
      number *= 1000;
    }
    else if (unit == "ms") {
      number *= 1000000;
    }

    return number;
  };

  Schedule(json &data, std::string name) {
    name_ = name;
    auto &clients = data[name]["Clients"];

    // gen process instance
    for (int i = 0; i < clients.size(); i++) {
      json::iterator it = clients[i].begin();
      processes_[it.key()] = Process(it.key());
    }

    // gen epoch instance
    for (int i = 0; i < clients.size(); i++) {
      json::iterator it = clients[i].begin();
      Process &p = processes_[it.key()];

      auto &epochs = it.value()["Epochs"];
      for (auto &epoch : epochs) {
        json::iterator it = epoch.begin();
        p.epochs_[it.key()] = Epoch(it.key());
      }
    }

    // gen_pass_instance
    for (int i = 0; i < clients.size(); i++) {
      json::iterator it = clients[i].begin();
      Process &p = processes_[it.key()];

      auto &epochs = it.value()["Epochs"];
      for (auto &epoch : epochs) {
        json::iterator it = epoch.begin();
        Epoch &e = p.epochs_[it.key()];

        auto &runnables = it.value()["Runnables"];
        for (auto &runnable : runnables) {
          json::iterator it = runnable.begin();
          e.passes_[it.key()] = Pass(it.key());
        }
      }
    }

    // gen pass ref for process
    for (auto &p : processes_) {
      for (auto &e : p.second.epochs_) {
        for (auto &pass : e.second.passes_) {
          p.second.passes_ptr_[pass.first] = &pass.second;
        }
      }
    }

    for (int i = 0; i < clients.size(); i++) {
      json::iterator it = clients[i].begin();
      Process &p = processes_[it.key()];

      auto &epochs = it.value()["Epochs"];
      for (auto &epoch : epochs) {
        json::iterator it = epoch.begin();
        Epoch &e = p.epochs_[it.key()];

        auto &runnables = it.value()["Runnables"];
        for (int runnable_idx = 0; runnable_idx < runnables.size(); runnable_idx++) {
          auto &runnable = runnables[runnable_idx];
          json::iterator it = runnable.begin();
          Pass &pass = e.passes_[it.key()];
          pass.epochs_name_ = e.epoch_name_;
          pass.father_process_ = &p;
          auto &resources = it.value()["Resources"];
          for (int r = 0; r < resources.size(); r++) {
            if (resources[r] == "CPU") {
              pass.resources_.push_back(ResourceType::CPU);
            }
            else if (resources[r] == "GPU") {
              pass.resources_.push_back(ResourceType::GPU);
            }
            else if (resources[r] == "DLA") {
              pass.resources_.push_back(ResourceType::DLA);
            }
            else if (resources[r] == "CUDA_STREAM") {
              // Sanity check ONLY, next runnable's resource must be GPU
              assert(runnable_idx + 1 < runnables.size());
              auto &next_resource = runnables[runnable_idx + 1].begin().value()["Resources"];
              if (next_resource[0] != "GPU") {
                std::cerr << "CUDA_STREAM pass must be followed by GPU pass." << std::endl;
              }
            }
            else if (resources[r] == "CUDLA_STREAM") {
              // Sanity check ONLY, next runnable's resource must be DLA
              assert(runnable_idx + 1 < runnables.size());
              auto &next_resource = runnables[runnable_idx + 1].begin().value()["Resources"];
              if (next_resource[0] != "DLA") {
                std::cerr << "CUDLA_STREAM pass must be followed by DLA pass." << std::endl;
              }
            }
            else {
              std::cerr << "not implemented: " << resources[r] << std::endl;
              exit(-1);
            }
          }

          auto &dependencies = it.value()["Dependencies"];
          for (auto &d : dependencies) {
            std::string d_name = std::string(d);
            size_t dot = d_name.find('.');
            assert(dot != std::string::npos);
            std::string proc_name = d_name.substr(0, dot);  // Before the first period
            std::string pass_name = d_name.substr(dot + 1);

            if (processes_.find(proc_name) == processes_.end()) {
              std::cerr << "could not find process" << std::endl;
              exit(-1);
            }

            if (processes_[proc_name].passes_ptr_.find(pass_name) == processes_[proc_name].passes_ptr_.end()) {
              std::cerr << "could not find pass in process" << std::endl;
              exit(-1);
            }
            pass.dependencies_.push_back(processes_[proc_name].passes_ptr_[pass_name]);
          }

          std::string wcet = std::string(it.value()["WCET"]);
          if (wcet != "") {
            pass.wect_ = ParseTime(wcet);
          }
        }
      }
      p.SOC_name_ = it.value()["SOC"];
    }

    auto &SOCs = data[name]["SOC"];
    for (auto &SOC : SOCs) {
      json::iterator it = SOC.begin();
      resources_[it.key()] = std::unordered_map<ResourceType, std::vector<Resource>>();
      auto &resources = it.value()["Resources"];
      for (auto resource = resources.begin(); resource != resources.end(); resource++) {
        if (resource.key() == "CPU") {
          for (auto &cpu : resource.value()) {
            if (resources_[it.key()].find(ResourceType::CPU) == resources_[it.key()].end()) {
              resources_[it.key()][ResourceType::CPU] = std::vector<Resource>();
            }
            resources_[it.key()][ResourceType::CPU].push_back({ResourceType::CPU, cpu});
          }
        }
        else if (resource.key() == "GPU") {
          for (auto &gpu : resource.value()) {
            if (resources_[it.key()].find(ResourceType::GPU) == resources_[it.key()].end()) {
              resources_[it.key()][ResourceType::GPU] = std::vector<Resource>();
            }
            resources_[it.key()][ResourceType::GPU].push_back({ResourceType::GPU, gpu});
          }
        }
        else if (resource.key() == "DLA") {
          for (auto &dla : resource.value()) {
            if (resources_[it.key()].find(ResourceType::DLA) == resources_[it.key()].end()) {
              resources_[it.key()][ResourceType::DLA] = std::vector<Resource>();
            }
            resources_[it.key()][ResourceType::DLA].push_back({ResourceType::DLA, dla});
          }
        } else {
          std::cerr << "not supported" << std::endl;
          exit(-1);
        }
      }
    }

    auto &hyperepochs = data[name]["Hyperepochs"];
    for (auto &hp : hyperepochs) {
      json::iterator it = hp.begin();
      std::string epochs_name = it.key();
      hyperepoch_[epochs_name] = Epochs(epochs_name);
      auto &epochs_json = it.value();
      Epochs &epochs = hyperepoch_[epochs_name];

      for (auto &resource : epochs_json["Resources"]) {
        std::string r_name = std::string(resource);
        size_t dot = r_name.find('.');
        assert(dot != std::string::npos);
        std::string SOC_name = r_name.substr(0, dot);  // Before the first period
        std::string res_name = r_name.substr(dot + 1);
        if (epochs.resource_list_.find(SOC_name) == epochs.resource_list_.end()) {
          epochs.resource_list_[SOC_name] = std::vector<Resource>();
        }

        if (res_name.substr(0, 3) == "CPU") {
          epochs.resource_list_[SOC_name].push_back({ResourceType::CPU, res_name});
        }
        else if (res_name.substr(0, 4) == "dGPU") {
          epochs.resource_list_[SOC_name].push_back({ResourceType::GPU, res_name});
        }
        else if (res_name.substr(0, 3) == "DLA") {
          epochs.resource_list_[SOC_name].push_back({ResourceType::DLA, res_name});
        } else {
          std::cerr << " hyperepoch not supported" << std::endl;
          exit(-1);
        }
      }

      epochs.period_ = ParseTime(epochs_json["Period"]);

      //for (auto iter = epochs_json["Epochs"].begin(); iter != epochs_json["Epochs"].end(); iter++) {
      for (auto &iter : epochs_json["Epochs"]) {
        std::string epoch_name = epochs_name + "." + std::string(iter.begin().key());
        Epoch *epoch_ptr = nullptr;
        for (auto &p : processes_) {
          if (p.second.epochs_.find(epoch_name) != p.second.epochs_.end()) {
            epoch_ptr = &(p.second.epochs_[epoch_name]);
            break;
          }
        }
        assert(epoch_ptr != nullptr);
        epochs.epochs_ptr_[epoch_name] = epoch_ptr;
        epoch_ptr->frame_ = iter.begin().value()["Frames"];
        epoch_ptr->period_ = ParseTime(iter.begin().value()["Period"]);
      }
    }

    for (auto eps : hyperepoch_) {
      for (auto ep : eps.second.epochs_ptr_) {
        epochs_period_[ep.first] = ep.second->period_;
        epochs_frame_[ep.first] = ep.second->frame_;
      }
    }
  }

  std::string name_;
  std::unordered_map<std::string, Process> processes_;
  std::unordered_map<std::string, Epochs> hyperepoch_;
  // SOC name -> ResourceType -> Resources
  std::unordered_map<std::string, std::unordered_map<ResourceType, std::vector<Resource>>> resources_;
  std::unordered_map<std::string,int64_t> epochs_period_;
  std::unordered_map<std::string,int64_t> epochs_frame_;

};

class ScheduleReader {
public:
  ScheduleReader(std::string file_name) {
    std::ifstream f(file_name);
    if (!f.is_open()) {
      std::cerr << "Could not find " << file_name << std::endl;
      exit(-1);
    }
    json data = json::parse(f);

    std::string version = data["Version"];
    if (version != "3.0.0") {
      std::cerr << "version is not supported" << std::endl;
      exit(-1);
    }

    for (auto &item : data.items()) {
      if (item.key() != "Version") {
        schedules_.emplace_back(data, item.key());
      }
    }
  }
  std::vector<Schedule> schedules_;
};