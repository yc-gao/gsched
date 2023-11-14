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

  asio::streambuf rbuf_;
  asio::streambuf wbuf_;

  SchedulerProxy(typename Protocol::socket sock) : sock_(std::move(sock)) {}

public:
  void OnFailure(const asio::error_code &error) {}

  void StartSend() {
    auto buf = wbuf_.data();
    asio::async_write(
        sock_, buf,
        [this, self = this->shared_from_this()](const asio::error_code &error,
                                                std::size_t bytes_transferred) {
          if (error) {
            OnFailure(error);
          } else {
            wbuf_.consume(bytes_transferred);
            if (wbuf_.size()) {
              StartSend();
            }
          }
        });
  }
  void StartRecv() {}

  template <typename F> void OnConnect(F &&cb) {}
  template <typename F> void OnDisconnect(F &&cb) {}

  void SendRaw(const void *addr, std::size_t size) {
    auto buf = wbuf_.prepare(size);
    std::memcpy(buf.data(), addr, size);
    wbuf_.commit(size);

    if (wbuf_.size() > size) {
      StartSend();
    }
  }

  void SendConnect() {}
  void SendDisconnect() {}

  template <typename... Args> static pointer_type Create(Args &&...args) {
    return pointer_type(new self_type(std::forward<Args>(args)...));
  }
};

} // namespace gsched
