#include "asio/io_context.hpp"
#include "asio/signal_set.hpp"
#include "gflags/gflags.h"

#include "gsched/gsched.h"
#include "gsched/logging.h"

DEFINE_string(cfg, "", "app config");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argv[0]);

  auto cfg = gsched::AppConfig::FromFile(FLAGS_cfg);

  GSCHED_INFO << "[server] cfg: " << cfg.ToString() << std::endl;

  asio::io_context ctx;
  gsched::SchedulerServer server(&ctx, std::move(cfg));

  asio::signal_set signals(ctx, SIGINT, SIGTERM);
  signals.async_wait([&](const asio::error_code &err, int) {
    if (err == asio::error::operation_aborted) {
      return;
    }
    GSCHED_CHECK(!err) << err.message();
    if (!err) {
      server.Stop();
    }
  });

  server.OnStop([&]() { signals.cancel(); });
  ctx.run();
  return 0;
}
