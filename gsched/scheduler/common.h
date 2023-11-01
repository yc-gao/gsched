#pragma once
#include <cstring>
#include <string>

#include "gsched/logging.h"

namespace gsched {

struct Packet {
  enum PacketType { RESPONSE, CONNECT, DISCONNECT, ASKRUN, RUNDONE };

  struct Header {
    std::size_t size;
    PacketType type;
  };

  struct ConnectRequest {
    std::size_t size;
    char identity[128];
  };
  struct DisconnectRequest {};

  struct AskRunRequest {};
  struct RunDoneRequest {};

  struct Response {
    PacketType req_type;
    int error_code;
  };

  static void make_connect(std::size_t size, void *buf,
                           const std::string &identity) {
    CHECK(size >= (sizeof(Header) + sizeof(ConnectRequest)) &&
          sizeof(ConnectRequest::identity) >= identity.size())
        << "make connect packet failed, size: " << size
        << ", needed: " << (sizeof(Header) + sizeof(ConnectRequest))
        << ", identity size: " << identity.size();
    Header *header = reinterpret_cast<Header *>(buf);
    header->type = PacketType::CONNECT;
    header->size = size - sizeof(*header);
    ConnectRequest *req =
        reinterpret_cast<ConnectRequest *>((char *)buf + sizeof(*header));
    req->size = identity.size();
    std::memcpy(req->identity, identity.data(), identity.size());
  }

  static void make_disconnect(std::size_t size, void *buf) {
    CHECK(size >= sizeof(Header) + sizeof(DisconnectRequest))
        << "make disconnect packet failed";
    Header *header = reinterpret_cast<Header *>(buf);
    header->type = PacketType::DISCONNECT;
    header->size = size - sizeof(*header);
  }

  static void make_askrun(std::size_t size, void *buf) {
    CHECK(size >= sizeof(Header) + sizeof(AskRunRequest))
        << "make askrun packet failed";
    Header *header = reinterpret_cast<Header *>(buf);
    header->type = PacketType::ASKRUN;
    header->size = size - sizeof(*header);
  }

  static void make_rundone(std::size_t size, void *buf) {
    CHECK(size >= sizeof(Header) + sizeof(RunDoneRequest))
        << "make rundone packet failed";
    Header *header = reinterpret_cast<Header *>(buf);
    header->type = PacketType::RUNDONE;
    header->size = size - sizeof(*header);
  }

  static void make_response(std::size_t size, void *buf, PacketType req_type,
                            int error_code) {
    CHECK(size >= sizeof(Header) + sizeof(Response))
        << "make response packet failed";
    Header *header = reinterpret_cast<Header *>(buf);
    header->type = PacketType::RESPONSE;
    header->size = size - sizeof(*header);
    Response *resp =
        reinterpret_cast<Response *>((char *)buf + sizeof(*header));
    resp->req_type = req_type;
    resp->error_code = error_code;
  }
};

} // namespace gsched
