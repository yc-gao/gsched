#include <csignal>

#include "boost/asio/io_context.hpp"

#include "gsched/AppConfig.h"
#include "gsched/Scheduler.h"
#include "gsched/gsched.h"
#include "gsched/logging.h"

DEFINE_string(node, "{}", "node config");
DEFINE_string(conns, "[]", "conn config");

int main(int argc, char *argv[]) {
  std::signal(SIGINT, SIG_IGN);
  std::signal(SIGTERM, SIG_IGN);

  gsched::Init(argc, argv);

  gsched::NodeConfig node = gsched::NodeConfig::FromString(FLAGS_node);
  std::vector<gsched::ConnConfig> conns =
      gsched::BaseConfig<std::vector<gsched::ConnConfig>>::FromString(
          FLAGS_conns);

  GSCHED_LOG(INFO) << "node config:\n"
                   << gsched::NodeConfig::Dump(node, 2) << std::endl;

  boost::asio::io_context ctx;
  gsched::SchedulerClient s(ctx, std::move(node), std::move(conns));

  ctx.run();
  return 0;
}
