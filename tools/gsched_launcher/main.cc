#include <signal.h>

#include <functional>

#include "gsched/AppConfig.h"
#include "gsched/common.h"
#include "gsched/gsched.h"
#include "gsched/logging.h"

#include "boost/format.hpp"
#include "boost/process.hpp"
#include "boost/process/extend.hpp"

DEFINE_string(cfg, "app.json", "app config path");

namespace {

template <typename... Args>
boost::process::child Launch(boost::asio::io_context &ctx, std::string exe,
                             Args &&...args) {
  ((GSCHED_LOG(INFO) << "launch process: " << exe)
   << ... << (boost::format(" '%1%'") % args));

  boost::process::child c(ctx, boost::process::search_path(std::move(exe)),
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

  // TODO: retire exit code for each child
  childen.emplace_back(Launch(ctx, "gsched_server", "--cfg", FLAGS_cfg));
  std::transform(
      cfg.nodes.begin(), cfg.nodes.end(), std::back_inserter(childen),
      [&](const auto &node) {
        return Launch(ctx, "gsched_loader", "--node",
                      gsched::NodeConfig::Dump(node), "--conns",
                      gsched::BaseConfig<decltype(cfg.conns)>::Dump(cfg.conns));
      });

  ctx.run();
  return 0;
}
