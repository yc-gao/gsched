#include <numeric>
#include <regex>

#include "SchedulerClient.h"
#include "asio/io_context.hpp"
#include "gflags/gflags.h"
#include "gsched.h"
#include "logging.h"
#include "utils/StringUtils.h"

DEFINE_string(cfg, "", "app config");
DEFINE_string(nodes, "", "node list");

int main(int argc, char *argv[]) {
  std::signal(SIGINT, SIG_IGN);
  std::signal(SIGTERM, SIG_IGN);

  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argv[0]);

  // load config
  auto cfg = gsched::AppConfig::FromFile(FLAGS_cfg);
  std::vector<std::string> nodes =
      gsched::util::StringSplit(FLAGS_nodes, std::regex(",\\s*"));
  GSCHED_INFO << "[gsched-loader] nodes: "
              << gsched::util::StringJoin(",", nodes) << std::endl;
  GSCHED_INFO << "[gsched-loader] cfg: " << cfg.ToString() << std::endl;

  // wait for shutdown
  bool any_error = false;
  asio::io_context ctx;
  std::vector<std::unique_ptr<gsched::SchedulerClient>> clients;  // cannot move
  for (auto &&node : nodes) {
    auto iter = std::find_if(
        cfg.nodes.begin(), cfg.nodes.end(),
        [&](const auto &node_cfg) { return node_cfg.node == node; });
    if (iter == cfg.nodes.end()) {
      GSCHED_ERROR << "[gsched-loader] can not load node, name: " << node;
      any_error = true;
    } else {
      clients.emplace_back(
          std::make_unique<gsched::SchedulerClient>(&ctx, cfg, *iter));
    }
  }

  ctx.run();
  any_error =
      any_error || std::accumulate(clients.begin(), clients.end(), false,
                                   [](bool flag, const auto &client) {
                                     return flag || client->GetLastError();
                                   });
  return any_error;
}
