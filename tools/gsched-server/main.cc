#include <memory>
#include <vector>

#include "asio/io_context.hpp"
#include "asio/signal_set.hpp"
#include "gflags/gflags.h"

#include "gsched/Scheduler.h"
#include "gsched/gsched.h"
#include "gsched/logging.h"
#include "gsched/utils/ShmUtils.h"

DEFINE_string(cfg, "", "app config");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argv[0]);

  // load config
  auto cfg = gsched::AppConfig::FromFile(FLAGS_cfg);
  GSCHED_INFO << "[gsched-server] cfg: " << cfg.ToString() << std::endl;

  // init shm
  std::vector<std::shared_ptr<void>> shms;
  std::transform(cfg.nodes.begin(), cfg.nodes.end(), std::back_inserter(shms),
                 [](const gsched::NodeConfig &cfg) -> std::shared_ptr<void> {
                   if (!cfg.buf_size) {
                     return nullptr;
                   }
                   gsched::util::ShmDestroy("gsched-" + cfg.node);
                   auto buf = gsched::util::ShmCreate<>("gsched-" + cfg.node,
                                                        cfg.buf_size);
                   GSCHED_CHECK(buf)
                       << "[gsched-server] create shm failed, node: "
                       << cfg.node << ", buf size: " << cfg.buf_size;
                   return buf;
                 });

  // wait for shutdown
  asio::io_context ctx;
  asio::signal_set signals(ctx, SIGTERM, SIGINT);
  gsched::SchedulerServer server(&ctx, std::move(cfg));
  signals.async_wait([&](const asio::error_code &ec, int sig) {
    GSCHED_CHECK(!ec) << ec.message();
    GSCHED_INFO << "[gsched-server] recv signal " << sig
                << ", prepare to shutdown";
    server.Stop();
  });

  ctx.run();
  auto ec = server.GetLastError();
  if (ec) {
    GSCHED_ERROR << "[gsched-server] something failed: " << ec.message();
    return 1;
  }
  return 0;
}
