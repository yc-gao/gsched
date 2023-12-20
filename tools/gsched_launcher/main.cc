#include "asio/io_context.hpp"
#include "asio/signal_set.hpp"

#include "gsched/AppConfig.h"
#include "gsched/gsched.h"
#include "gsched/logging.h"
#include "gsched/utils/Process.h"

DEFINE_string(cfg, "app.json", "app config path");

int main(int argc, char *argv[]) {
  gsched::Init(argc, argv);

  gsched::AppConfig cfg =
      gsched::GschedConfig::FromFile<gsched::AppConfig>(FLAGS_cfg);
  GSCHED_LOG(INFO) << "app config: " << std::endl
                   << gsched::GschedConfig::Dump(cfg, 2) << std::endl;

  std::vector<gsched::Process> processes;
  GSCHED_LOG(INFO) << "launch server: "
                   << "gsched_server --cfg " << FLAGS_cfg << std::endl;
  processes.emplace_back(
      gsched::Process::Create("gsched_server", "--cfg", FLAGS_cfg));

  for (auto &node : cfg.nodes) {
    GSCHED_LOG(INFO) << "launch loader: "
                     << "gsched_loader --node '"
                     << gsched::GschedConfig::Dump(node) << "' --conns '"
                     << gsched::GschedConfig::Dump(cfg.conns) << "'"
                     << std::endl;
    processes.emplace_back(gsched::Process::Create(
        "gsched_loader", "--node", gsched::GschedConfig::Dump(node), "--conns",
        gsched::GschedConfig::Dump(cfg.conns)));
  }

  asio::io_context ctx;
  asio::signal_set sig(ctx, SIGINT, SIGTERM);
  sig.async_wait([&](const asio::error_code &, int) {
    for (auto &p : processes) {
      p.Kill();
    }
    for (auto &p : processes) {
      p.Join();
    }
  });
  ctx.run();
  return 0;
}
