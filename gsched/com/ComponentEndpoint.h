#pragma once

#include <deque>

#include "ChannelBuffer.h"
#include "MessageLoop.h"

namespace gsched {
namespace com {

template <typename Protocol>
class ComponentEndpoint
    : public MessageLoop<Protocol, ComponentEndpoint<Protocol>> {
  using base_type = MessageLoop<Protocol, ComponentEndpoint<Protocol>>;

  struct Packet {
    enum Type { NONE, OK, CHANNEL, DATA };
    Type type;
    union {
      char data[128];
      struct {
        char channel[64];
        std::size_t size;
      };
    };
  };

  std::deque<Slice> slices_;

  using base_type::base_type;

public:
  using base_type::OnMessage;
  template <typename F> void OnChannel(F &&cb) {
    OnMessage([cb = std::forward<F>(cb)](const void *data, std::size_t size) {
      const Packet *packet = reinterpret_cast<const Packet *>(data);
      if (packet->type == Packet::CHANNEL) {
        cb(std::string(packet->channel));
        return true;
      }
      return false;
    });
  }
  template <typename F> void OnData(F &&cb) {
    OnMessage([cb = std::forward<F>(cb)](const void *data, std::size_t size) {
      const Packet *packet = reinterpret_cast<const Packet *>(data);
      if (packet->type == Packet::DATA) {
        cb(std::string(packet->channel), packet->size);
        return true;
      }
      return false;
    });
  }

  using base_type::SendRaw;
  void RegisterChannel(const std::string &channel) {
    GSCHED_CHECK(channel.size() <= sizeof(Packet::channel) - 1)
        << "channel size overflow";
    Packet packet;
    packet.type = Packet::CHANNEL;
    std::memcpy(packet.channel, channel.data(), channel.size());
    packet.channel[channel.size()] = '\0';
    SendRaw(&packet, sizeof(packet));
  }

  void SendData(Slice slice) {}
};

} // namespace com
} // namespace gsched
