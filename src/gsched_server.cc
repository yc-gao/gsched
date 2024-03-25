#include <memory>
#include <vector>

#include "asio/io_context.hpp"
#include "asio/signal_set.hpp"
#include "gflags/gflags.h"

#include "SchedulerServer.h"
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
    if (node.buf_size) {
      auto slot = "gsched-" + node.node;
      gsched::util::ShmDestroy(slot);
      auto buf = gsched::util::ShmCreate<>(slot, node.buf_size);
      if (buf) {
        shms.emplace_back(std::move(buf));
      } else {
        GSCHED_FATAL << "[gsched-server] create shm failed, node: " << node.node
                     << ", slot: " << slot << ", size: " << node.buf_size;
      }
    }
  }

  // wait for shutdown
  asio::io_context ctx;
  std::weak_ptr<gsched::SchedulerServer> server{
      std::make_shared<gsched::SchedulerServer>(&ctx, std::move(cfg))};

  asio::signal_set signals(ctx, SIGTERM, SIGINT);
  signals.async_wait([server](const asio::error_code &ec, int sig) {
    if (ec == asio::error::operation_aborted) {
      return;
    }
    GSCHED_INFO << "[gsched-server] recv signal " << sig
                << ", prepare to shutdown";
    if (auto ptr = server.lock()) {
      ptr->Stop();
    }
  });

  int ret = 0;
  if (auto ptr = server.lock()) {
    ptr->OnStop([&](const asio::error_code &ec) {
      if (ec) {
        GSCHED_ERROR << "[gsched-server] server exit with error, msg: "
                     << ec.message();
        ret = ec.value();
      }
      signals.cancel();
    });
  }

  ctx.run();
  return ret;
}
