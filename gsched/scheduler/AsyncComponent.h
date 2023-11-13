#pragma once
#include "ChannelStorage.h"
#include "Com.h"

namespace gsched {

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
  void Commit(const std::string &channel) { com_->SendChannel(channel); }
  void Consume(const std::string &channel_name) {
    std::vector<char> tmp;
    auto &&channel = storage_.buffer(channel_name);
    channel.front(tmp);
    channel.flip();
  }
};

} // namespace gsched
