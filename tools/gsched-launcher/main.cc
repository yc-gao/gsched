#include <cerrno>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>

#include <algorithm>
#include <csignal>
#include <vector>

#include "gflags/gflags.h"
#include "glog/logging.h"

#include "gsched/AppConfig.h"
#include "gsched/logging.h"
#include "gsched/utils/StringUtils.h"

DEFINE_string(cfg, "", "app config");

namespace {
std::function<void(int)> shutdown_handler([](int) {});
void signal_handler(int signal) { shutdown_handler(signal); }
} // namespace

struct Process {
  std::string name;
  std::vector<std::string> argv;
  std::vector<std::string> environ;

  pid_t pid;
};

Process CreateProcess(const gsched::ProcessConfig &cfg, char **environ) {
  Process p;
  p.name = cfg.name;

  // init argv
  if (cfg.cpus.size()) {
    p.argv.push_back("taskset");
    p.argv.push_back("-c");
    p.argv.push_back(gsched::util::StringJoin(",", cfg.cpus));
  }
  if (cfg.type == "master") {
    p.argv.push_back("gsched-server");
    p.argv.push_back("-cfg");
    p.argv.push_back(FLAGS_cfg);
  } else if (cfg.type == "client") {
    p.argv.push_back("gsched-loader");
    p.argv.push_back("-cfg");
    p.argv.push_back(FLAGS_cfg);
    p.argv.push_back("-nodes");
    p.argv.push_back(gsched::util::StringJoin(",", cfg.nodes));
  } else {
    p.argv.insert(p.argv.end(), cfg.argv.begin(), cfg.argv.end());
  }

  // init env
  for (int i = 0; environ[i] != NULL; i++) {
    p.environ.emplace_back(environ[i]);
  }
  p.environ.insert(p.environ.end(), cfg.environ.begin(), cfg.environ.end());

  return p;
}

pid_t SpawnProcess(Process &p) {
  std::vector<char *> argv;
  std::transform(p.argv.begin(), p.argv.end(), std::back_inserter(argv),
                 [](std::string &arg) { return &arg.at(0); });
  argv.push_back(NULL);

  std::vector<char *> envs;
  std::transform(p.environ.begin(), p.environ.end(), std::back_inserter(envs),
                 [](std::string &arg) { return &arg.at(0); });
  envs.push_back(NULL);

  if (posix_spawnp(&p.pid, argv[0], NULL, NULL, argv.data(), envs.data())) {
    p.pid = -1;
  }
  return p.pid;
}

int main(int argc, char *argv[], char **environ) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  google::InitGoogleLogging(argv[0]);

  std::signal(SIGINT, signal_handler);
  std::signal(SIGTERM, signal_handler);

  // load config
  auto cfg = gsched::AppConfig::FromFile(FLAGS_cfg);

  // create processes
  std::vector<Process> processes;
  std::transform(cfg.processes.begin(), cfg.processes.end(),
                 std::back_inserter(processes),
                 [environ](const gsched::ProcessConfig &cfg) {
                   return CreateProcess(cfg, environ);
                 });

  // spawn processes
  for (auto &p : processes) {
    SpawnProcess(p);
    if (p.pid != -1) {
      GSCHED_INFO << "[gsched-launcher] spawn process"
                  << ", pid: " << p.pid
                  << ", args: " << gsched::util::StringJoin(" ", p.argv);
    } else {
      GSCHED_ERROR << "[gsched-launcher] spawn process failed, args: "
                   << gsched::util::StringJoin(" ", p.argv);
    }
  }

  // wait for shutdown
  shutdown_handler = [&](int sig) {
    GSCHED_INFO << "[gsched-launcher] recv signal " << sig
                << " prepare to shutdown";
    for (auto &p : processes) {
      if (p.pid != -1) {
        GSCHED_INFO << "[gsched-launcher] shutdown process " << p.pid;
        kill(p.pid, SIGTERM);
      }
    }
  };

  while (1) {
    int wstatus;
    pid_t pid = wait(&wstatus);
    if (pid != -1) {
      if (WIFEXITED(wstatus)) {
        GSCHED_INFO << "[gsched-launcher] process " << pid
                    << " exited, status: " << WEXITSTATUS(wstatus);
      } else if (WIFSIGNALED(wstatus)) {
        GSCHED_INFO << "[gsched-launcher] process " << pid
                    << " exited, signal: " << WTERMSIG(wstatus)
                    << ", coredump: " << WCOREDUMP(wstatus);
      } else {
        GSCHED_ERROR << "[gsched-launcher] process " << pid
                     << " exited, unknown reason , status: 0x" << std::hex
                     << wstatus;
      }
      for (auto &p : processes) {
        if (p.pid == pid) {
          p.pid = -1;
        }
      }
    } else if (errno == ECHILD) {
      break;
    } else {
      GSCHED_ERROR << "[gsched-launcher] wait issue, errno: " << errno;
      break;
    }
  }

  return 0;
}
