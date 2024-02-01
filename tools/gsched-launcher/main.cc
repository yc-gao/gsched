#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>

#include <algorithm>
#include <csignal>
#include <vector>

#include "asio/io_context.hpp"
#include "asio/signal_set.hpp"
#include "gflags/gflags.h"

#include "gsched/gsched.h"
#include "gsched/logging.h"
#include "gsched/utils/StringUtils.h"

DEFINE_string(cfg, "", "app config");

struct Process {
  std::string name;
  std::vector<std::string> argv;

  pid_t pid;
  int exit_code{-1};
};

int main(int argc, char *argv[], char **environ) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);

  auto cfg = gsched::AppConfig::FromFile(FLAGS_cfg);
  std::vector<Process> processes;
  for (auto &&p_cfg : cfg.processes) {
    Process p;
    p.name = p_cfg.name;
    if (p_cfg.type == "master") {
      p.argv.push_back("gsched-server");
      p.argv.push_back("-cfg");
      p.argv.push_back(FLAGS_cfg);
    } else if (p_cfg.type == "client") {
      p.argv.push_back("gsched-loader");
      p.argv.push_back("-cfg");
      p.argv.push_back(FLAGS_cfg);
      p.argv.push_back("-nodes");
      p.argv.push_back(gsched::util::StringJoin(",", p_cfg.nodes));
    } else {
      p.argv = p_cfg.argv;
    }
    std::vector<char *> tmp;
    std::transform(p.argv.begin(), p.argv.end(), std::back_inserter(tmp),
                   [](std::string &arg) { return &arg.at(0); });
    tmp.push_back(NULL);
    if (posix_spawnp(&p.pid, tmp[0], NULL, NULL, tmp.data(), environ)) {
      GSCHED_ERROR << "[gsched-launcher] spawn process failed, args: "
                   << gsched::util::StringJoin(" ", p.argv);
      std::raise(SIGTERM);
      break;
    }
    GSCHED_INFO << "[gsched-launcher] launch process pid: " << p.pid
                << " argv: " << gsched::util::StringJoin(" ", p.argv);
    processes.emplace_back(std::move(p));
  }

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
          for (auto &p : processes) {
            GSCHED_INFO << "[gsched-launcher] shutdown process " << p.pid;
            kill(p.pid, SIGTERM);
          }
          signals.async_wait(cb);
        } break;
        default: {
          // TODO: may lose signal
          int wstatus;
          pid_t pid = waitpid(-1, &wstatus, WNOHANG);
          auto &p = *std::find_if(processes.begin(), processes.end(),
                                  [pid](auto &&p) { return p.pid == pid; });
          p.exit_code = WEXITSTATUS(wstatus);
          if (p.exit_code) {
            GSCHED_ERROR << "[gsched-launcher] process " << p.pid
                         << " stopped, code: " << p.exit_code;
          }
          if (std::any_of(processes.begin(), processes.end(),
                          [](auto &p) { return p.exit_code == -1; })) {
            signals.async_wait(cb);
          }
        } break;
        }
      };
  if (processes.size()) {
    signals.async_wait(cb);
  }
  ctx.run();
  GSCHED_INFO << "[gsched-launcher] all processes shutdown";
  return 0;
}
