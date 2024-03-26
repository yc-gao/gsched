#include <memory>
#include <vector>

#include "SchedulerServer.h"
#include "asio/io_context.hpp"
#include "asio/signal_set.hpp"
#include "gflags/gflags.h"
#include "gsched.h"
#include "logging.h"
#include "utils/ShmUtils.h"

DEFINE_string(cfg, "", "app config");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argv[0]);

  // load config
  auto cfg = gsched::AppConfig::FromFile(FLAGS_cfg);
  GSCHED_INFO << "[gsched-server] cfg: " << cfg.ToString() << std::endl;

  // init shm
  std::vector<std::shared_ptr<void>> shms;
  for (const auto &node : cfg.nodes) {
    if (!node.buf_size) {
      continue;
    }
    std::string slot = "gsched-" + node.node;
    gsched::util::ShmDestroy(slot);
    auto buf = gsched::util::ShmCreate<>(slot, node.buf_size);
    if (!buf) {
      GSCHED_ERROR << "[gsched-server] create shm failed, node: " << node.node
                   << ", size: " << node.buf_size;
      return 1;
    }
    shms.emplace_back(std::move(buf));
  }

  // wait for shutdown
  asio::io_context ctx;
  asio::signal_set signals(ctx, SIGTERM, SIGINT);
  gsched::SchedulerServer server(&ctx, std::move(cfg));
  signals.async_wait([&](const asio::error_code &, int sig) {
    GSCHED_INFO << "[gsched-server] recv signal " << sig
                << ", prepare to shutdown";
    server.Stop();
  });

  ctx.run();

  return server.GetLastError().value();
}
