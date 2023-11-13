#pragma once
#include <chrono>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include <asio.hpp>
#include <gsl/span>

#include "AsyncIO.h"
#include "ChannelStorage.h"
#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Component.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

class ComPlugin {
  Component *comp_;
  ChannelStorage &storage_;
  asio::io_context &ctx_;
  std::unordered_map<std::string, ConnectionConfig> connections_;

public:
  ComPlugin(Component *comp, ChannelStorage &storage, asio::io_context &ctx,
            const std::string &conn)
      : comp_(comp), storage_(storage), ctx_(ctx),
        connections_(
            CfgFromString<std::unordered_map<std::string, ConnectionConfig>>(
                conn)) {}

  void Start() {}
  void Shutdown() {}
};

class AsyncComponent : public Component {
  ChannelStorage storage_;
  std::unique_ptr<ComPlugin> com_;

public:
  using Component::Component;

  void AsyncComInit(void *ctx, const std::string &connections) override {
    com_ = std::make_unique<ComPlugin>(
        this, storage_, *reinterpret_cast<asio::io_context *>(ctx),
        connections);
  }
  void Start() override { com_->Start(); }
  void Shutdown() override { com_->Shutdown(); }

  auto GetBuffer(const std::string &channel) {
    return storage_.buffer(channel).front();
  }
  auto GetBuffer(const std::string &channel, std::size_t size) {
    return storage_.buffer(channel).front(size);
  }
  void Commit(const std::string &channel) {}
  void Consume(const std::string &channel_name) {
    std::vector<char> tmp;
    auto &&channel = storage_.buffer(channel_name);
    channel.front(tmp);
    channel.flip();
  }
};

} // namespace gsched
