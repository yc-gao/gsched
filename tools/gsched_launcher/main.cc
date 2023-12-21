#include <signal.h>

#include <functional>

#include "gsched/AppConfig.h"
#include "gsched/gsched.h"
#include "gsched/logging.h"

#include "boost/format.hpp"
#include "boost/process.hpp"
#include "boost/process/extend.hpp"

DEFINE_string(cfg, "app.json", "app config path");

namespace {

class ProcessHandler : public boost::process::extend::async_handler {
  std::function<void(pid_t, int, const std::error_code &)> handler_;

public:
  ProcessHandler(const ProcessHandler &) = default;
  ProcessHandler(ProcessHandler &&) = default;
  ProcessHandler &operator=(const ProcessHandler &) = default;
  ProcessHandler &operator=(ProcessHandler &&) = default;

  ProcessHandler(
      std::function<void(pid_t, int, const std::error_code &)> handler)
      : handler_(std::move(handler)) {}

  template <typename Executor>
  std::function<void(int, const std::error_code &)>
  on_exit_handler(Executor &exec) {
    return [handler = this->handler_, pid = exec.pid](
               int code, const std::error_code &ec) { handler(pid, code, ec); };
  }
};

template <typename... Args>
boost::process::child Launch(std::string exe, Args &&...args) {
  ((GSCHED_LOG(INFO) << "launch process: " << exe)
   << ... << (boost::format(" '%1%'") % args));

  boost::process::child c(boost::process::search_path(std::move(exe)),
                          std::forward<Args>(args)...);
  return c;
}

template <typename... Args>
boost::process::child Launch(boost::asio::io_context &ctx,
                             ProcessHandler &handler, std::string exe,
                             Args &&...args) {
  ((GSCHED_LOG(INFO) << "launch process: " << exe)
   << ... << (boost::format(" '%1%'") % args));

  boost::process::child c(ctx, handler,
                          boost::process::search_path(std::move(exe)),
                          std::forward<Args>(args)...);
  return c;
}

} // namespace

int main(int argc, char *argv[]) {
  gsched::Init(argc, argv);

  gsched::AppConfig cfg = gsched::AppConfig::FromFile(FLAGS_cfg);

  boost::asio::io_context ctx;
  std::vector<boost::process::child> childen;

  boost::asio::signal_set signals(ctx, SIGINT, SIGTERM);
  signals.async_wait([&](const boost::system::error_code &error, int signal) {
    for (auto &c : childen) {
      if (c.running()) {
        kill(SIGTERM, c.id());
      }
    }
  });

  ProcessHandler handler([&](pid_t pid, int code, const std::error_code &ec) {
    GSCHED_LOG(INFO) << "process " << pid << " exit with code " << code
                     << std::endl;
    if (std::none_of(childen.begin(), childen.end(),
                     [](auto &c) { return c.running(); })) {
      signals.cancel();
    }
  });
  childen.emplace_back(
      Launch(ctx, handler, "gsched_server", "--cfg", FLAGS_cfg));
  std::transform(
      cfg.nodes.begin(), cfg.nodes.end(), std::back_inserter(childen),
      [&](const auto &node) {
        return Launch(ctx, handler, "gsched_loader", "--node",
                      gsched::NodeConfig::Dump(node), "--conns",
                      gsched::BaseConfig<decltype(cfg.conns)>::Dump(cfg.conns));
      });

  ctx.run();
  return 0;
}
