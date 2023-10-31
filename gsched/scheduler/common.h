#pragma once
#include <cstring>

#include "gsched/logging.h"

namespace gsched {

struct Packet {
  struct Header {
    std::size_t size;
    enum { CONNECT, DISCONNECT, REQUEST, REPORT, RESPONSE } type;
  };
  struct ConnectRequest {
    std::size_t size;
    char identity[128];
  };
  struct Response {
    int error_code;
  };

  static void make_connect(std::size_t size, void *buf,
                           const std::string &identity) {
    CHECK(size >= sizeof(Header) + sizeof(ConnectRequest) &&
          sizeof(ConnectRequest::identity) <= identity.size())
        << "make connect packet failed";
    Header *header = reinterpret_cast<Header *>(buf);
    header->type = Header::CONNECT;
    header->size = size - sizeof(*header);
    ConnectRequest *req =
        reinterpret_cast<ConnectRequest *>((char *)buf + sizeof(*header));
    req->size = identity.size();
    std::memcpy(req->identity, identity.data(), identity.size());
  }
  static void make_response(std::size_t size, void *buf, int code) {
    CHECK(size >= sizeof(Header) + sizeof(Response))
        << "make response packet failed";
    Header *header = reinterpret_cast<Header *>(buf);
    header->type = Header::RESPONSE;
    header->size = size - sizeof(*header);
    Response *resp =
        reinterpret_cast<Response *>((char *)buf + sizeof(*header));
    resp->error_code = code;
  }
};

} // namespace gsched
