#include <csignal>

#include "gsched/AppConfig.h"
#include "gsched/Scheduler.h"
#include "gsched/gsched.h"
#include "gsched/logging.h"

#include "boost/asio/io_context.hpp"
#include "boost/asio/signal_set.hpp"

DEFINE_string(cfg, "app.json", "app config path");

int main(int argc, char *argv[]) {
  std::signal(SIGINT, SIG_IGN);
  gsched::Init(argc, argv);

  gsched::AppConfig cfg = gsched::AppConfig::FromFile(FLAGS_cfg);
  GSCHED_LOG(INFO) << "app config:\n" << gsched::AppConfig::Dump(cfg, 2);

  boost::asio::io_context ctx;
  gsched::Scheduler s(ctx, std::move(cfg));

  boost::asio::signal_set signals(ctx, SIGTERM);
  signals.async_wait(
      [&](const boost::system::error_code &error, int signal) { s.Stop(); });

  ctx.run();
  return 0;
}
