#pragma once
#include <cstring>
#include <string>

#include "gsched/logging.h"

namespace gsched {

struct Packet {
  enum PacketType { NONE, CONNECT, DISCONNECT, FIRE, ASKRUN, COUNT, DATA };
  enum FireType { IDENTITY };

  struct Header {
    PacketType type;
    std::size_t size;
  };

  struct ConnectRequest {
    constexpr static PacketType packet_type = PacketType::CONNECT;
  };
  struct FireRequest {
    constexpr static PacketType packet_type = PacketType::FIRE;
    FireType type;
    union {
      struct {
        std::size_t identity_size;
        char identity[128];
      };
    };

    static FireRequest FronIdentity(const std::string &identity) {
      FireRequest req;
      req.type = FireType::IDENTITY;
      CHECK(sizeof(FireRequest::identity) >= identity.size())
          << "make identity fire packet failed";
      req.identity_size = identity.size();
      std::memcpy(req.identity, identity.data(), identity.size());
      return req;
    }
  };
  struct AskRunRequest {
    constexpr static PacketType packet_type = PacketType::ASKRUN;
  };
  struct DataRequest {
    constexpr static PacketType packet_type = PacketType::DATA;
    std::size_t channel_size;
    char channel[128];
    char data[];
  };
  struct DisconnectRequest {
    constexpr static PacketType packet_type = PacketType::DISCONNECT;
  };
};

} // namespace gsched
