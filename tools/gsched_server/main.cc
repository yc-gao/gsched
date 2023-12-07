#include "asio/io_context.hpp"
#include "asio/signal_set.hpp"

#include "gsched/AppConfig.h"
#include "gsched/gsched.h"
#include "gsched/logging.h"
#include "gsched/scheduler/SchedulerServer.h"

DEFINE_string(cfg, "", "app config path");

int main(int argc, char *argv[]) {
  gsched::Init(argc, argv);

  gsched::AppConfig cfg =
      gsched::GschedConfig::FromFile<gsched::AppConfig>(FLAGS_cfg);
  GSCHED_LOG(INFO) << "app config: " << std::endl
                   << gsched::GschedConfig::Dump(cfg, 2) << std::endl;

  asio::io_context ctx;
  gsched::SchedulerServer s(ctx, std::move(cfg));

  asio::signal_set sig(ctx, SIGINT, SIGTERM);
  sig.async_wait([&](const asio::error_code &ec, int) {
    GSCHED_CHECK(!ec);
    s.Stop();
  });
  ctx.run();
  return 0;
}
