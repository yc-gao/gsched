#pragma once
#include <cstring>
#include <string>

#include "gsched/logging.h"

namespace gsched {

struct Packet {
  enum class PacketType { NONE, CONNECT, DISCONNECT, FIRE, REQUEST, COUNT };

  struct Header {
    PacketType type;
    std::size_t size;
  };

  Header header;
  char data[];
};

} // namespace gsched
