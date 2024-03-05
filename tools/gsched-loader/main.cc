#include <regex>

#include "asio/io_context.hpp"
#include "gflags/gflags.h"

#include "gsched/Scheduler.h"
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

  GSCHED_INFO << "[loader] nodes: " << gsched::util::StringJoin(",", nodes)
              << std::endl;
  GSCHED_INFO << "[loader] cfg: " << cfg.ToString() << std::endl;

  // wait for shutdown
  std::signal(SIGINT, SIG_IGN);
  std::signal(SIGTERM, SIG_IGN);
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
  ctx.run();
  return 0;
}
