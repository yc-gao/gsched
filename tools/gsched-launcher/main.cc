#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>

#include <algorithm>
#include <csignal>
#include <memory>
#include <vector>

#include "asio/io_context.hpp"
#include "asio/signal_set.hpp"
#include "gflags/gflags.h"
#include "glog/logging.h"

#include "gsched/gsched.h"
#include "gsched/logging.h"
#include "gsched/utils/StringUtils.h"

DEFINE_string(cfg, "", "app config");
DEFINE_bool(dry, false, "dry run");

struct Process {
  std::string name;
  std::vector<std::string> argv;
  std::vector<std::string> environ;

  pid_t pid;
};

int main(int argc, char *argv[], char **environ) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  google::InitGoogleLogging(argv[0]);

  // load config
  auto cfg = gsched::AppConfig::FromFile(FLAGS_cfg);

  // spawn processes
  std::vector<std::unique_ptr<Process>> all_processes;
  std::transform(
      cfg.processes.begin(), cfg.processes.end(),
      std::back_inserter(all_processes),
      [environ](const gsched::ProcessConfig &p_cfg) {
        auto p = std::make_unique<Process>();
        p->name = p_cfg.name;

        // setup env
        std::vector<char *> envs;
        for (int i = 0; environ[i] != NULL; i++) {
          p->environ.emplace_back(environ[i]);
        }
        p->environ.insert(p->environ.end(), p_cfg.environ.begin(),
                          p_cfg.environ.end());
        std::transform(p->environ.begin(), p->environ.end(),
                       std::back_inserter(envs),
                       [](std::string &arg) { return &arg.at(0); });
        envs.push_back(NULL);

        // setup argv
        std::vector<char *> argv;
        if (p_cfg.cpus.size()) {
          p->argv.push_back("taskset");
          p->argv.push_back("-c");
          p->argv.push_back(gsched::util::StringJoin(",", p_cfg.cpus));
        }
        if (p_cfg.type == "master") {
          p->argv.push_back("gsched-server");
          p->argv.push_back("-cfg");
          p->argv.push_back(FLAGS_cfg);
        } else if (p_cfg.type == "client") {
          p->argv.push_back("gsched-loader");
          p->argv.push_back("-cfg");
          p->argv.push_back(FLAGS_cfg);
          p->argv.push_back("-nodes");
          p->argv.push_back(gsched::util::StringJoin(",", p_cfg.nodes));
        } else {
          p->argv = p_cfg.argv;
        }
        std::transform(p->argv.begin(), p->argv.end(), std::back_inserter(argv),
                       [](std::string &arg) { return &arg.at(0); });
        argv.push_back(NULL);

        // spawn process
        if (FLAGS_dry || 0 == posix_spawnp(&p->pid, argv[0], NULL, NULL,
                                           argv.data(), envs.data())) {
          GSCHED_INFO << "[gsched-launcher] spawn process"
                      << ", pid: " << p->pid
                      << ", args: " << gsched::util::StringJoin(" ", p->argv);
        } else {
          GSCHED_ERROR << "[gsched-launcher] spawn process failed, args: "
                       << gsched::util::StringJoin(" ", p->argv);
          p->pid = -1;
        }
        return p;
      });

  // wait for shutdown
  asio::io_context ctx;
  asio::signal_set signals(ctx, SIGINT, SIGTERM, SIGCHLD);

  std::function<void(const asio::error_code &, int)> cb =
      [&](const asio::error_code &err, int signal) {
        if (err == asio::error::operation_aborted) {
          return;
        }
        GSCHED_CHECK(!err) << err.message();
        switch (signal) {
        case SIGINT:
        case SIGTERM: {
          GSCHED_INFO << "[gsched-launcher] recv signal " << signal
                      << " prepare to shutdown";
          bool need_wait = false;
          for (auto &p : all_processes) {
            if (p->pid != -1) {
              GSCHED_INFO << "[gsched-launcher] shutdown process " << p->pid;
              kill(p->pid, SIGTERM);
              need_wait = true;
            }
          }
          if (need_wait) {
            signals.async_wait(cb);
          }
        } break;
        case SIGCHLD: {
          while (1) {
            int wstatus;
            pid_t pid = waitpid(-1, &wstatus, WNOHANG);
            if (pid <= 0) {
              break;
            }
            all_processes.erase(
                std::remove_if(all_processes.begin(), all_processes.end(),
                               [pid](auto &p) { return p->pid == pid; }),
                all_processes.end());
            if (WIFEXITED(wstatus)) {
              GSCHED_INFO << "[gsched-launcher] process " << pid
                          << " stopped, code: " << WEXITSTATUS(wstatus);
            } else if (WIFSIGNALED(wstatus)) {
              GSCHED_INFO << "[gsched-launcher] process " << pid
                          << " stopped, signal: " << WTERMSIG(wstatus)
                          << ", coredump: " << WCOREDUMP(wstatus);
            } else {
              GSCHED_FATAL << "undefined state";
            }
          }
          if (std::count_if(all_processes.begin(), all_processes.end(),
                            [](auto &p) { return p->pid != -1; })) {
            signals.async_wait(cb);
          }
        } break;
        default:
          GSCHED_FATAL << "unexpected signal: " << signal;
          break;
        }
      };
  if (std::count_if(all_processes.begin(), all_processes.end(),
                    [](auto &p) { return p->pid != -1; })) {
    signals.async_wait(cb);
  }
  ctx.run();
  GSCHED_INFO << "[gsched-launcher] all processes shutdown";
  return 0;
}
