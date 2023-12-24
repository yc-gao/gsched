#include <csignal>

#include "gsched/AppConfig.h"
#include "gsched/Scheduler.h"
#include "gsched/gsched.h"
#include "gsched/logging.h"

#include "asio/io_context.hpp"
#include "asio/signal_set.hpp"

DEFINE_string(cfg, "app.json", "app config path");

int main(int argc, char *argv[]) {
  std::signal(SIGINT, SIG_IGN);
  gsched::Init(argc, argv);

  gsched::AppConfig cfg = gsched::AppConfig::FromFile(FLAGS_cfg);
  GSCHED_LOG(INFO) << "app config:\n" << gsched::AppConfig::Dump(cfg, 2);

  asio::io_context ctx;
  gsched::Scheduler s(ctx, std::move(cfg));

  asio::signal_set signals(ctx, SIGTERM);
  signals.async_wait(
      [&](const asio::error_code &error, int signal) { s.Stop(); });

  ctx.run();
  return 0;
}
