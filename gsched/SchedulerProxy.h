#pragma once
#include <asio.hpp>
#include <memory>

namespace gsched {

template <typename Protocol>
class SchedulerProxy
    : public std::enable_shared_from_this<SchedulerProxy<Protocol>> {
  using self_type = SchedulerProxy<Protocol>;
  using pointer_type = std::shared_ptr<self_type>;

  typename Protocol::socket sock_;

  SchedulerProxy(typename Protocol::socket sock) : sock_(std::move(sock)) {}

public:
  void StartRecv() {}

  template <typename F> void OnConnect(F &&cb) {}
  template <typename F> void OnDisconnect(F &&cb) {}

  void SendConnect() {}
  void SendDisconnect() {}

  template <typename... Args> static pointer_type Create(Args &&...args) {
    return pointer_type(new self_type(std::forward<Args>(args)...));
  }
};

} // namespace gsched
