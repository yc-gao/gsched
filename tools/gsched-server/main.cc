#include "asio/io_context.hpp"
#include "gflags/gflags.h"

#include "gsched/gsched.h"

DEFINE_string(cfg, "", "app config");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argc, argv);

  auto cfg = gsched::AppConfig::FromFile(FLAGS_cfg);

  GSCHED_INFO << "[server] cfg: " << cfg.ToString() << std::endl;

  asio::io_context ctx;
  gsched::SchedulerServer s(&ctx, std::move(cfg));
  // TODO: SIGINT, SIGTERM
  ctx.run();
  return 0;
}
