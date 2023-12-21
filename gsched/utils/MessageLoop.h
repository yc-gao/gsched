#pragma once

#include <cstring>
#include <functional>
#include <memory>

#include "boost/asio/read.hpp"
#include "boost/asio/streambuf.hpp"
#include "boost/asio/write.hpp"

#include "gsched/logging.h"

namespace gsched {

template <typename Protocol>
class MessageLoop : public std::enable_shared_from_this<MessageLoop<Protocol>> {
  using self_type = MessageLoop<Protocol>;
  struct Header {
    std::uint64_t size;
    char data[];
  };

  typename Protocol::socket sock_;

  boost::asio::streambuf rbuf_;
  boost::asio::streambuf wbuf_;

  std::function<void(const void *, std::size_t)> msg_cb_{
      [](const void *, std::size_t) {}};
  std::function<void()> disconnect_cb_{[]() {}};

  MessageLoop(typename Protocol::socket sock) : sock_(std::move(sock)) {}

public:
  // Header.size == 0 as end mark
  void StartRecv() {
    if (rbuf_.size() >= sizeof(Header)) {
      Header header = *reinterpret_cast<const Header *>(rbuf_.data().data());
      rbuf_.consume(sizeof(Header));

      if (!header.size) {
        disconnect_cb_();
        return;
      }

      if (rbuf_.size() >= header.size) {
        msg_cb_(rbuf_.data().data(), header.size);
        rbuf_.consume(header.size);
        StartRecv();
      } else {
        boost::asio::async_read(
            sock_, rbuf_,
            boost::asio::transfer_at_least(header.size - rbuf_.size()),
            [this, msg_size = header.size, self = this->shared_from_this()](
                const boost::system::error_code &ec,
                std::size_t bytes_transferred) {
              GSCHED_CHECK(!ec) << "asio read error: " << ec.message();
              msg_cb_(rbuf_.data().data(), msg_size);
              rbuf_.consume(msg_size);
              StartRecv();
            });
      }
    } else {
      boost::asio::async_read(
          sock_, rbuf_,
          boost::asio::transfer_at_least(sizeof(Header) - rbuf_.size()),
          [this,
           self = this->shared_from_this()](const boost::system::error_code &ec,
                                            std::size_t bytes_transferred) {
            GSCHED_CHECK(!ec) << "asio read error: " << ec.message();
            StartRecv();
          });
    }
  }
  template <typename F> void OnMessage(F &&cb) {
    msg_cb_ = [prev = std::move(msg_cb_),
               cb = std::forward<F>(cb)](const void *data, std::size_t size) {
      prev(data, size);
      cb(data, size);
    };
  }
  template <typename F> void OnDisconnect(F &&cb) {
    disconnect_cb_ = [prev = std::move(disconnect_cb_),
                      cb = std::forward<F>(cb)]() {
      prev();
      cb();
    };
  }

  void StartSend() {
    GSCHED_CHECK(wbuf_.size()) << "empty send buffer";
    boost::asio::async_write(sock_, wbuf_,
                             [this, self = this->shared_from_this()](
                                 const boost::system::error_code &ec,
                                 std::size_t bytes_transferred) {
                               GSCHED_CHECK(!ec)
                                   << "asio write error: " << ec.message();
                               if (wbuf_.size()) {
                                 StartSend();
                               }
                             });
  }

  void SendRaw(const void *data, std::size_t size) {
    auto buf = wbuf_.prepare(sizeof(Header) + size);
    Header *header = reinterpret_cast<Header *>(buf.data());
    header->size = size;
    if (size) {
      std::memcpy(header->data, data, size);
    }
    wbuf_.commit(sizeof(Header) + size);
    if (wbuf_.size() == sizeof(Header) + size) {
      StartSend();
    }
  }

  template <typename T> void Send(const T &val) { SendRaw(&val, sizeof(val)); }

  void Close() { SendRaw(nullptr, 0); }

  typename Protocol::socket &Socket() { return sock_; }

  template <typename... Args>
  static std::shared_ptr<self_type> Create(Args &&...args) {
    return std::shared_ptr<self_type>(
        new self_type(std::forward<Args>(args)...));
  }
};

} // namespace gsched
