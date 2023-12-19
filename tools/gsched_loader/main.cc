#include <vector>

#include "asio/io_context.hpp"
#include "asio/signal_set.hpp"

#include "gsched/AppConfig.h"
#include "gsched/gsched.h"
#include "gsched/logging.h"
#include "gsched/scheduler/SchedulerClient.h"

DEFINE_string(node, "", "node config");
DEFINE_string(conns, "", "connections config");

int main(int argc, char *argv[]) {
  gsched::Init(argc, argv);

  gsched::NodeConfig node_cfg =
      gsched::GschedConfig::FromString<gsched::NodeConfig>(FLAGS_node);
  std::vector<gsched::ConnConfig> conns_cfg =
      gsched::GschedConfig::FromString<std::vector<gsched::ConnConfig>>(
          FLAGS_conns);
  GSCHED_LOG(INFO) << "node config: " << std::endl
                   << gsched::GschedConfig::Dump(node_cfg, 2) << std::endl;
  GSCHED_LOG(INFO) << "conns config: " << std::endl
                   << gsched::GschedConfig::Dump(conns_cfg, 2) << std::endl;

  asio::io_context ctx;
  gsched::SchedulerClient s(ctx, std::move(node_cfg), std::move(conns_cfg));

  asio::signal_set sig(ctx, SIGINT, SIGTERM);
  sig.async_wait([&](const asio::error_code &ec, int) {
    GSCHED_CHECK(!ec);
    s.Stop();
  });
  ctx.run();
  return 0;
}
