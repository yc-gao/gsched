#include <regex>

#include "asio/io_context.hpp"
#include "asio/signal_set.hpp"
#include "gflags/gflags.h"

#include "gsched/gsched.h"
#include "gsched/utils/StringUtils.h"

DEFINE_string(cfg, "", "app config");
DEFINE_string(nodes, "", "node list");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argv[0]);

  // load config
  auto cfg = gsched::AppConfig::FromFile(FLAGS_cfg);

  std::vector<std::string> nodes;
  const std::regex ws_re(",\\s*");
  std::copy(std::sregex_token_iterator(FLAGS_nodes.begin(), FLAGS_nodes.end(),
                                       ws_re, -1),
            std::sregex_token_iterator(), std::back_inserter(nodes));

  GSCHED_INFO << "[loader] cfg: " << cfg.ToString() << std::endl;
  GSCHED_INFO << "[loader] nodes: " << gsched::util::StringJoin(",", nodes)
              << std::endl;

  // wait for shutdown
  asio::io_context ctx;
  std::vector<std::unique_ptr<gsched::SchedulerClient>> clients;
  std::transform(nodes.begin(), nodes.end(), std::back_inserter(clients),
                 [&](const std::string &node) {
                   return std::make_unique<gsched::SchedulerClient>(
                       &ctx, cfg,
                       *std::find_if(cfg.nodes.begin(), cfg.nodes.end(),
                                     [&](const auto &node_cfg) {
                                       return node_cfg.node == node;
                                     }));
                 });

  asio::signal_set signals(ctx, SIGINT, SIGTERM);
  for (auto &client : clients) {
    client->OnStop([&]() {
      if (std::all_of(clients.begin(), clients.end(),
                      [](auto &client) { return client->Stopped(); })) {
        signals.cancel();
      }
    });
  }
  if (clients.size()) {
    signals.async_wait([&](const asio::error_code &err, int) {
      if (err == asio::error::operation_aborted) {
        return;
      }
      GSCHED_CHECK(!err) << err.message();
      for (auto &client : clients) {
        client->Stop();
      }
    });
  }

  ctx.run();
  return 0;
}
