#include "gsched/AppConfig.h"
#include "gsched/gsched.h"
#include "gsched/logging.h"

#include "boost/format.hpp"
#include "boost/process.hpp"

DEFINE_string(cfg, "app.json", "app config path");

template <typename... Args>
boost::process::child Launch(std::string exe, Args &&...args) {
  ((GSCHED_LOG(INFO) << "launch process: " << exe)
   << ... << (boost::format(" '%1%'") % args));

  boost::process::child c(boost::process::search_path(std::move(exe)),
                          std::forward<Args>(args)...);
  return c;
}

int main(int argc, char *argv[]) {
  gsched::Init(argc, argv);

  gsched::AppConfig cfg = gsched::AppConfig::FromFile(FLAGS_cfg);

  std::vector<boost::process::child> childen;
  childen.emplace_back(Launch("gsched_server", "--cfg", FLAGS_cfg));

  std::transform(
      cfg.nodes.begin(), cfg.nodes.end(), std::back_inserter(childen),
      [&](const auto &node) {
        return Launch("gsched_loader", "--node", gsched::NodeConfig::Dump(node),
                      "--conns",
                      gsched::BaseConfig<decltype(cfg.conns)>::Dump(cfg.conns));
      });

  for (auto &c : childen) {
    c.wait();
    GSCHED_LOG(INFO) << "process " << c.id() << " exit with code "
                     << c.exit_code() << std::endl;
  }

  return 0;
}
