#pragma once

#include <memory>
#include <utility>

#include "asio/read.hpp"
#include "asio/write.hpp"

#include "gsched/logging.h"

namespace gsched {
namespace com {

template <typename Protocol, typename Inhert>
class IOBase : public std::enable_shared_from_this<Inhert> {
  using self_type = Inhert;

  typename Protocol::socket sock_;

public:
  IOBase(typename Protocol::socket sock) : sock_(std::move(sock)) {}

  template <typename F> void DoRecv(void *data, std::size_t size, F &&cb) {
    asio::async_read(
        sock_, asio::buffer(data, size),
        asio::transfer_exactly(size),
        [cb = std::forward<F>(cb),
         self = this->shared_from_this()](const asio::error_code &ec,
                                          std::size_t bytes_transferred) {
          GSCHED_CHECK(!ec) << "asio read error: " << ec.message();
          cb();
        });
  }
  template <typename T, typename F> void DoSend(T &&buf, F &&cb) {
    asio::async_write(
        sock_, std::forward<T>(buf),
        [cb = std::forward<F>(cb),
         self = this->shared_from_this()](const asio::error_code &ec,
                                          std::size_t bytes_transferred) {
          GSCHED_CHECK(!ec) << "asio write error: " << ec.message();
          cb();
        });
  }
  template <typename F>
  void DoSend(const void *data, std::size_t size, F &&cb) {
    asio::async_write(
        sock_, asio::buffer(data, size),
        asio::transfer_exactly(size),
        [cb = std::forward<F>(cb),
         self = this->shared_from_this()](const asio::error_code &ec,
                                          std::size_t bytes_transferred) {
          GSCHED_CHECK(!ec) << "asio write error: " << ec.message();
          cb();
        });
  }

  typename Protocol::socket &Socket() { return sock_; }

  template <typename... Args>
  static std::shared_ptr<self_type> Create(Args &&...args) {
    return std::shared_ptr<self_type>(
        new self_type(std::forward<Args>(args)...));
  }
};

} // namespace com
} // namespace gsched
