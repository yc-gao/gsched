#include <signal.h>

#include <functional>

#include "gsched/gsched.h"
#include "gsched/utils.h"

#include "boost/asio/io_service.hpp"
#include "boost/format.hpp"
#include "boost/process.hpp"
#include "boost/process/extend.hpp"

DEFINE_string(cfg, "app.json", "app config path");

namespace {

struct ExitHandler : boost::process::extend::async_handler {
  std::function<void(pid_t, int exit_code, const std::error_code &ec)> handler;
  template <typename F> ExitHandler(F &&f) : handler(std::forward<F>(f)) {}

  template <typename Executor>
  std::function<void(int, const std::error_code &)>
  on_exit_handler(Executor &exec) {
    auto handler_ = this->handler;
    return
        [handler_, pid = exec.pid](int exit_code, const std::error_code &ec) {
          handler_(pid, exit_code, ec);
        };
  }
};

template <typename F, typename... Args>
boost::process::child Launch(boost::asio::io_service &ctx, F handler,
                             std::string exe, Args &&...args) {
  ((GSCHED_LOG(INFO) << "launch process: " << exe)
   << ... << (boost::format(" '%1%'") % args));

  boost::process::child c(ctx, ExitHandler{std::move(handler)},
                          boost::process::search_path(std::move(exe)),
                          std::forward<Args>(args)...);
  return c;
}

} // namespace

int main(int argc, char *argv[]) {
  gsched::Init(argc, argv);

  gsched::AppConfig cfg = gsched::AppConfig::FromFile(FLAGS_cfg);

  boost::asio::io_service ctx;
  std::vector<boost::process::child> childen;

  boost::asio::signal_set signals(ctx, SIGINT, SIGTERM);
  signals.async_wait([&](const boost::system::error_code &error, int signal) {
    for (auto &c : childen) {
      if (c.running()) {
        if (!kill(c.id(), SIGTERM)) {
          GSCHED_LOG(INFO) << "shutdown process " << c.id();
        } else {
          GSCHED_LOG(INFO) << "kill process " << c.id() << " failed, errno "
                           << errno;
        }
      }
    }
  });

  auto exit_handler = [&signals](pid_t pid, int exit_code,
                                 const std::error_code &ec) {
    GSCHED_LOG(INFO) << "process " << pid << " exit with code " << exit_code
                     << " (" << ec.message() << ")";
    signals.cancel();
  };
  childen.emplace_back(
      Launch(ctx, exit_handler, "gsched_server", "--cfg", FLAGS_cfg));
  std::transform(
      cfg.nodes.begin(), cfg.nodes.end(), std::back_inserter(childen),
      [&](const auto &node) {
        auto iter = cfg.schedule.resources.find(node.node);
        if (iter != cfg.schedule.resources.end() &&
            !iter->second.cpus.empty()) {
          if (iter->second.policy.empty()) {
            return Launch(
                ctx, exit_handler, "taskset", "--cpu-list",
                gsched::StrJoin(",", iter->second.cpus), "gsched_loader",
                "--node", gsched::NodeConfig::Dump(node), "--conns",
                gsched::BaseConfig<decltype(cfg.conns)>::Dump(cfg.conns));
          } else {
            return Launch(
                ctx, exit_handler, "chrt",
                std::string("--") + iter->second.policy,
                std::to_string(iter->second.priority), "taskset", "--cpu-list",
                gsched::StrJoin(",", iter->second.cpus), "gsched_loader",
                "--node", gsched::NodeConfig::Dump(node), "--conns",
                gsched::BaseConfig<decltype(cfg.conns)>::Dump(cfg.conns));
          }
        } else {
          return Launch(
              ctx, exit_handler, "gsched_loader", "--node",
              gsched::NodeConfig::Dump(node), "--conns",
              gsched::BaseConfig<decltype(cfg.conns)>::Dump(cfg.conns));
        }
      });

  ctx.run();
  return 0;
}
