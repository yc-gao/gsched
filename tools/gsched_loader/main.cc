#include <asio.hpp>
#include <gflags/gflags.h>

#include "gsched/gsched.h"

DEFINE_string(node, "", "node of component");
DEFINE_string(server, "", "server addr");
DEFINE_string(cfg, "{}", "node config");
DEFINE_string(conn, "{}", "connection config");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argc, argv);

  gsched::NodeConfig::Entry cfg =
      gsched::NodeConfig::Entry::FromString(FLAGS_cfg);
  gsched::ConnConfig conn_cfg = gsched::ConnConfig::FromString(FLAGS_conn);
  GSCHED_LOG(INFO) << "node config: " << std::endl << cfg.Dump(2) << std::endl;
  GSCHED_LOG(INFO) << "conn config: " << std::endl
                   << conn_cfg.Dump(2) << std::endl;

  asio::io_context ctx;

  gsched::SchedulerClient client(ctx, FLAGS_server, FLAGS_node, std::move(cfg),
                                 std::move(conn_cfg));
  client.Start();

  asio::signal_set signals(ctx, SIGINT, SIGTERM);
  signals.async_wait([&](const asio::error_code &error, int sig) {
    if (!error) {
      GSCHED_LOG(INFO) << "recv signal " << sig << ", prepare to shutdown...";
      client.Shutdown();
    } else {
      GSCHED_LOG(ERROR) << "wait signal failed, msg: " << error.message();
    }
  });

  ctx.run();
  GSCHED_LOG(INFO) << FLAGS_node << " node shutdown successfully";
  return 0;
}
