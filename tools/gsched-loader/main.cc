#include <regex>

#include "asio/io_context.hpp"
#include "gflags/gflags.h"

#include "gsched/gsched.h"

DEFINE_string(cfg, "", "app config");
DEFINE_string(nodes, "", "node list");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argc, argv);

  auto cfg = gsched::AppConfig::FromFile(FLAGS_cfg);

  std::vector<std::string> nodes;
  const std::regex ws_re(",\\s*");
  std::copy(std::sregex_token_iterator(FLAGS_nodes.begin(), FLAGS_nodes.end(),
                                       ws_re, -1),
            std::sregex_token_iterator(), std::back_inserter(nodes));

  GSCHED_INFO << "[loader] cfg: " << cfg.ToString() << std::endl;
  GSCHED_INFO << "[loader] nodes: " << FLAGS_nodes << std::endl;

  asio::io_context ctx;
  gsched::SchedulerClient s(&ctx, std::move(cfg), std::move(nodes));
  ctx.run();
  return 0;
}
