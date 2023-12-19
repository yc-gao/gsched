#include <asio.hpp>
#include <gflags/gflags.h>

#include "gsched/gsched.h"

DEFINE_string(cfg, "app.json", "app config path");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argc, argv);

  gsched::AppConfig cfg = gsched::AppConfig::FromFile(FLAGS_cfg);
  GSCHED_LOG(INFO) << "app config: " << std::endl << cfg.Dump(2) << std::endl;

  asio::io_context ctx;

  gsched::SchedulerServer server(ctx, std::move(cfg));
  server.Start();

  asio::signal_set signals(ctx, SIGINT, SIGTERM);
  signals.async_wait([&](const asio::error_code &error, int sig) {
    if (!error) {
      GSCHED_LOG(INFO) << "recv signal " << sig << ", prepare to shutdown...";
      server.Shutdown();
    } else {
      GSCHED_LOG(ERROR) << "wait signal failed, msg: " << error.message();
    }
  });

  ctx.run();
  GSCHED_LOG(INFO) << "gsched_launcher shutdown successfully";
  return 0;
}
