#pragma once

#include <memory>

#include "asio/io_context.hpp"

namespace gsched {
namespace comm_detail {

template <typename Protocol>
class BaseProxy : public std::enable_shared_from_this<BaseProxy<Protocol>> {
  using pointer_type = std::shared_ptr<BaseProxy>;

  typename Protocol::socket sock_;

  std::string node_;

  BaseProxy(typename Protocol::socket sock) : sock_(std::move(sock)) {}
  BaseProxy(asio::io_context &ctx) : sock_(ctx) {}

public:
  void SendNode() {}
  void SendConnect() {}

  std::string Node() const { return node_; }
  void Node(std::string node) { node_ = std::move(node); }

  typename Protocol::socket &Socket() { return sock_; }
  template <typename F> void OnConnect(F &&cb) {}
  template <typename... Args> static pointer_type Create(Args &&...args) {
    return pointer_type(new BaseProxy(std::forward<Args>(args)...));
  }
};

} // namespace comm_detail
} // namespace gsched
