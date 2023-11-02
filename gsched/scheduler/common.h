#pragma once
#include <cstring>
#include <string>

#include "gsched/logging.h"

namespace gsched {

struct Packet {
  enum PacketType { RESPONSE, CONNECT, DISCONNECT };

  struct Header {
    std::size_t size;
    PacketType type;
  };

  struct ConnectRequest {};
  struct DisconnectRequest {};

  static void make_connect(std::size_t size, void *buf) {
    CHECK(size >= (sizeof(Header) + sizeof(ConnectRequest)))
        << "make connect packet failed";
    Header *header = reinterpret_cast<Header *>(buf);
    header->type = PacketType::CONNECT;
    header->size = size - sizeof(*header);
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
