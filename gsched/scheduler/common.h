#pragma once
#include <cstring>
#include <string>

#include "gsched/logging.h"

namespace gsched {

struct Packet {

  enum class PacketType { NONE, CONNECT, DISCONNECT, FIRE, REQUEST, COUNT };
  enum class FireType { IDENTITY, DATA, COUNT };
  enum class ReqType { ASKRUN, COUNT };

  struct Header {
    PacketType type;
    std::size_t size;
  };

  struct ConnectPacket {
    constexpr static PacketType packet_type = PacketType::CONNECT;
  };
  struct DisconnectPacket {
    constexpr static PacketType packet_type = PacketType::DISCONNECT;
  };

  struct FirePacket {
    constexpr static PacketType packet_type = PacketType::FIRE;
    FireType type;
    union {
      struct {
        std::size_t identity_size;
        char identity[128];
      };
      struct {
        std::size_t channel_size;
        char channel[128];
        char data[];
      };
    };

    static FirePacket make_identity(const std::string &identity) {
      FirePacket req;
      req.type = FireType::IDENTITY;
      CHECK(sizeof(FirePacket::identity) >= identity.size())
          << "make identity fire packet failed";
      req.identity_size = identity.size();
      std::memcpy(req.identity, identity.data(), identity.size());
      return req;
    }
  };

  struct ReqPacket {
    constexpr static PacketType packet_type = PacketType::REQUEST;
    ReqType type;

    static ReqPacket make_askrun() {
      ReqPacket req;
      req.type = ReqType::ASKRUN;
      return req;
    }
  };
};

} // namespace gsched
