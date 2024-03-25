#include <numeric>
#include <regex>

#include "asio/io_context.hpp"
#include "gflags/gflags.h"

#include "SchedulerClient.h"
#include "gsched.h"
#include "utils/StringUtils.h"

DEFINE_string(cfg, "", "app config");
DEFINE_string(nodes, "", "node list");

int main(int argc, char *argv[]) {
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
  std::signal(SIGINT, SIG_IGN);
  std::signal(SIGTERM, SIG_IGN);
  asio::io_context ctx;
  std::vector<gsched::SchedulerClient> clients;
  for (const auto &node : nodes) {
    auto iter = std::find_if(
        cfg.nodes.begin(), cfg.nodes.end(),
        [&](const auto &node_cfg) { return node_cfg.node == node; });
    if (iter == cfg.nodes.end()) {
      GSCHED_ERROR << "[gsched-loader] can not launch, node: " << node;
      continue;
    }
    gsched::SchedulerClient client(&ctx, cfg, *iter);
    clients.emplace_back(std::move(client));
  }

  ctx.run();

  int code = std::accumulate(
      clients.begin(), clients.end(), 0,
      [](int c, const auto &client) { return c + client.ExitCode(); });
  return code;
}
