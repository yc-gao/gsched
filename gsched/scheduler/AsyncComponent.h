#pragma once
#include "ChannelStorage.h"
#include "ComPlugin.h"

namespace gsched {

class AsyncComponent : public Component {
  std::unique_ptr<ComPlugin> com_;

public:
  using Component::Component;

  void AsyncComInit(void *ctx, const gsched::ConnConfig &conn_cfg) override {
    com_ = std::make_unique<ComPlugin>(
        this, *reinterpret_cast<asio::io_context *>(ctx), conn_cfg);
  }
  void Start() override { com_->Start(); }
  void Shutdown() override { com_->Shutdown(); }

  gsl::span<char> Fetch(const std::string &channel) {
    return com_->Fetch(channel);
  }
  void Consume(const std::string &channel_name) { com_->Consume(channel_name); }

  gsl::span<char> Prepare(const std::string &channel_name, std::size_t size) {
    return com_->Prepare(channel_name, size);
  }
  void Commit(const std::string &channel) { com_->Commit(channel); }
};

} // namespace gsched
