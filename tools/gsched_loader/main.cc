#include <asio.hpp>
#include <gflags/gflags.h>

#include "gsched/gsched.h"

DEFINE_string(identity, "hello", "identity of component");
DEFINE_string(server, "", "server addr");
DEFINE_string(cfg, "{}", "node config");
DEFINE_string(conn, "{}", "connection config");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argc, argv);

  asio::io_context ctx;

  gsched::NodeConfig::Entry cfg =
      gsched::NodeConfig::Entry::FromString(FLAGS_cfg);
  gsched::ConnConfig conn_cfg = gsched::ConnConfig::FromString(FLAGS_conn);
  LOG(INFO) << "node config: " << std::endl << cfg.Dump(2) << std::endl;
  LOG(INFO) << "conn config: " << std::endl << conn_cfg.Dump(2) << std::endl;
  gsched::SchedulerClient client(ctx, FLAGS_server, FLAGS_identity,
                                 std::move(cfg), std::move(conn_cfg));

  asio::signal_set signals(ctx, SIGINT, SIGTERM);
  signals.async_wait([&](const asio::error_code &error, int sig) {
    if (error) {
      LOG(ERROR) << "wait signal failed, msg: " << error.message();
    } else {
      LOG(INFO) << "recv signal " << sig << ", prepare to shutdown...";
      client.Shutdown();
    }
  });

  ctx.run();
  return 0;
}
