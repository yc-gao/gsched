#pragma once
#include <memory>
#include <queue>
#include <utility>

#include <asio.hpp>
#include <gsl/span>

#include "ChannelStorage.h"
#include "gsched/support/logging.h"

namespace gsched {

template <typename Protocol>
class EndpointProxy
    : public std::enable_shared_from_this<EndpointProxy<Protocol>> {
  using self_type = EndpointProxy<Protocol>;
  using pointer_type = std::shared_ptr<self_type>;
  using callback_type = std::function<void(const std::error_code &)>;

  struct Packet {
    char channel[128];
    std::size_t packet_size;
  };

  gsched::ChannelStorage &storage_;

  typename Protocol::socket sock_;

  std::vector<char> buf_;
  Packet packet_;
  std::queue<std::tuple<std::string, gsl::span<char>, callback_type>> squeue_;

  EndpointProxy(gsched::ChannelStorage &storage, typename Protocol::socket sock)
      : storage_(storage), sock_(std::move(sock)) {}

public:
  void Send(std::string channel, gsl::span<char> buf, callback_type cb) {
    squeue_.emplace(std::move(channel), std::move(buf), std::move(cb));
    if (squeue_.size() < 2) {
      StartSend();
    }
  }

  void StartSend() {
    auto &item = squeue_.front();
    auto &channel = std::get<0>(item);
    auto &buf = std::get<1>(item);
    auto &cb = std::get<2>(item);

    CHECK(channel.size() <= sizeof(Packet::channel) - 1)
        << "channel size overflow";
    std::memcpy(packet_.channel, channel.data(), channel.size());
    packet_.channel[channel.size()] = '\0';
    packet_.packet_size = buf.size();

    asio::async_write(
        sock_, asio::buffer(&packet_, sizeof(packet_)),
        [&, this](const asio::error_code &ec, std::size_t bytes_transferred) {
          if (ec) {
            cb(ec);
            squeue_.pop();
          } else {
            asio::async_write(sock_, asio::buffer(buf.data(), buf.size()),
                              [&, this](const asio::error_code &ec,
                                        std::size_t bytes_transferred) {
                                if (ec) {
                                  cb(ec);
                                  squeue_.pop();
                                } else {
                                  cb(std::error_code());
                                  squeue_.pop();
                                }
                                if (squeue_.size()) {
                                  StartSend();
                                }
                              });
          }
        });
  }

  void StartRecv() {
    buf_.resize(sizeof(Packet));
    asio::async_read(
        sock_, asio::buffer(buf_),
        [this, self = this->shared_from_this()](const asio::error_code &error,
                                                std::size_t bytes_transferred) {
          if (error == asio::error::eof && !bytes_transferred) {
            return;
          }
          if (error) {
            GSCHED_LOG(ERROR)
                << "EndpointProxy recv header failed, msg: " << error.message();
          } else {
            const Packet *packet =
                reinterpret_cast<const Packet *>(buf_.data());
            if (packet->packet_size) {
              std::string channel(packet->channel);
              buf_.resize(packet->packet_size);
              asio::async_read(
                  sock_, asio::buffer(buf_),
                  [this, channel = std::move(channel),
                   self = this->shared_from_this()](
                      const asio::error_code &error,
                      std::size_t bytes_transferred) {
                    if (error) {
                      GSCHED_LOG(ERROR)
                          << "EndpointProxy recv body failed, msg: "
                          << error.message();
                    } else {
                      storage_.Buffer(channel).front(buf_);
                      StartRecv();
                    }
                  });
            } else {
              StartRecv();
            }
          }
        });
  }

  typename Protocol::socket &Socket() { return sock_; }
  template <typename... Args> static pointer_type Create(Args &&...args) {
    return pointer_type(new self_type(std::forward<Args>(args)...));
  }
};

} // namespace gsched
