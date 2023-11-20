#pragma once
#include <memory>

#include <asio.hpp>

#include "ChannelStorage.h"
#include "gsched/logging.h"

namespace gsched {

template <typename Protocol>
class EndpointProxy
    : public std::enable_shared_from_this<EndpointProxy<Protocol>> {
  using self_type = EndpointProxy<Protocol>;
  using pointer_type = std::shared_ptr<self_type>;

  struct Packet {
    std::size_t channel_size;
    char channel[128];
    std::size_t packet_size;
  };

  gsched::ChannelStorage &storage_;

  typename Protocol::socket sock_;

  std::vector<char> buf_;
  Packet packet_;

  EndpointProxy(gsched::ChannelStorage &storage, typename Protocol::socket sock)
      : storage_(storage), sock_(std::move(sock)) {}

public:
  void Commit(std::string channel) { storage_.Buffer(channel).front(buf_); }
  void Send(const std::string &channel) {
    auto &&buf = storage_.Buffer(channel);
    buf.back_ref();

    packet_.channel_size = channel.size();
    std::memcpy(packet_.channel, channel.data(), channel.size());
    packet_.packet_size = buf.back().size();

    asio::async_write(
        sock_, asio::buffer(&packet_, sizeof(packet_)),
        [this, &buf, self = this->shared_from_this()](
            const asio::error_code &error, std::size_t bytes_transferred) {
          if (error) {
            LOG(ERROR) << "EndpointProxy send header failed, msg: "
                       << error.message();
            buf.back_unref();
          } else {
            asio::async_write(sock_, asio::buffer(buf.back()),
                              [this, &buf, self = this->shared_from_this()](
                                  const asio::error_code &error,
                                  std::size_t bytes_transferred) {
                                if (error) {
                                  LOG(ERROR)
                                      << "EndpointProxy send body failed, msg: "
                                      << error.message();
                                }
                                buf.back_unref();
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
            LOG(ERROR) << "EndpointProxy recv header failed, msg: "
                       << error.message();
          } else {
            const Packet *packet =
                reinterpret_cast<const Packet *>(buf_.data());
            if (packet->packet_size) {
              std::string channel(packet->channel, packet->channel_size);
              buf_.resize(packet->packet_size);
              asio::async_read(
                  sock_, asio::buffer(buf_),
                  [this, channel = std::move(channel),
                   self = this->shared_from_this()](
                      const asio::error_code &error,
                      std::size_t bytes_transferred) {
                    if (error) {
                      LOG(ERROR) << "EndpointProxy recv body failed, msg: "
                                 << error.message();
                    } else {
                      Commit(std::move(channel));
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
