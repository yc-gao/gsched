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
  struct DisconnectRequest {
    constexpr static PacketType packet_type = PacketType::DISCONNECT;
  };

  struct DataRequest {
    std::size_t identity_size;
    char identity[128];
    char data[];
  };

  template <typename T> static void make_connect(T &buf) {
    buf.resize(sizeof(Header) + sizeof(ConnectRequest));
    make_connect(buf.size(), buf.data());
  }
  static void make_connect(std::size_t size, void *buf) {
    CHECK(size >= (sizeof(Header) + sizeof(ConnectRequest)))
        << "make connect packet failed";
    Header *header = reinterpret_cast<Header *>(buf);
    header->type = PacketType::CONNECT;
    header->size = size - sizeof(*header);
  }

  template <typename T>
  static void make_fire(T &buf, FireType fire_type,
                        const std::string &identity) {
    buf.resize(sizeof(Header) + sizeof(FireRequest));
    make_fire(buf.size(), buf.data(), fire_type, identity);
  }
  static void make_fire(std::size_t size, void *buf, FireType fire_type,
                        const std::string &identity) {
    CHECK(size >= (sizeof(Header) + sizeof(FireRequest)))
        << "make fire packet failed";
    Header *header = reinterpret_cast<Header *>(buf);
    header->type = PacketType::FIRE;
    header->size = size - sizeof(*header);

    FireRequest *req =
        reinterpret_cast<FireRequest *>((char *)buf + sizeof(Header));
    CHECK(identity.size() <= sizeof(req->identity))
        << "make fire packet failed";
    req->type = fire_type;
    req->identity_size = identity.size();
    std::memcpy(req->identity, identity.data(), identity.size());
  }

  template <typename T> static void make_askrun(T &buf) {
    buf.resize(sizeof(Header) + sizeof(AskRunRequest));
    make_askrun(buf.size(), buf.data());
  }
  static void make_askrun(std::size_t size, void *buf) {
    CHECK(size >= (sizeof(Header) + sizeof(AskRunRequest)))
        << "make askrun packet failed";
    Header *header = reinterpret_cast<Header *>(buf);
    header->type = PacketType::ASKRUN;
    header->size = size - sizeof(*header);
  }

  template <typename T> static void make_disconnect(T &buf) {
    buf.resize(sizeof(Header) + sizeof(DisconnectRequest));
    make_disconnect(buf.size(), buf.data());
  }
  static void make_disconnect(std::size_t size, void *buf) {
    CHECK(size >= (sizeof(Header) + sizeof(DisconnectRequest)))
        << "make disconnect packet failed";
    Header *header = reinterpret_cast<Header *>(buf);
    header->type = PacketType::DISCONNECT;
    header->size = size - sizeof(*header);
  }
};

} // namespace gsched
