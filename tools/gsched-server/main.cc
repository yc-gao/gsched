#include "asio/io_context.hpp"
#include "asio/signal_set.hpp"
#include "gflags/gflags.h"

#include "gsched/gsched.h"
#include "gsched/logging.h"

DEFINE_string(cfg, "", "app config");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argv[0]);

  // load config
  auto cfg = gsched::AppConfig::FromFile(FLAGS_cfg);
  GSCHED_INFO << "[server] cfg: " << cfg.ToString() << std::endl;

  // wait for shutdown
  std::signal(SIGINT, SIG_IGN);
  std::signal(SIGTERM, SIG_IGN);

  asio::io_context ctx;
  gsched::SchedulerServer server(&ctx, std::move(cfg));
  ctx.run();
  return 0;
}
