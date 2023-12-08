#pragma once

namespace gsched {
namespace scheduler_detail {

struct Packet {
  enum PacketType { NONE, CONNECT, DISCONNECT, NODE, ASKRUN, COUNT };
  PacketType type;
  char node[64];
};

} // namespace scheduler_detail
} // namespace gsched
