#include "AsyncComPlugin.h"

#include "ChannelStorage.h"
#include "gsched/logging.h"

namespace {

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

  EndpointProxy(gsched::ChannelStorage &storage, typename Protocol::socket sock)
      : storage_(storage), sock_(std::move(sock)) {}

public:
  void Commit(std::string channel) { storage_.Buffer(channel).front(buf_); }

  void StartRecv() {
    buf_.resize(sizeof(Packet));
    asio::async_read(
        sock_, asio::buffer(buf_),
        [this, self = this->shared_from_this()](const asio::error_code &error,
                                                std::size_t bytes_transferred) {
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

} // namespace

namespace gsched {

void AsyncComPlugin::StartAccept() {
  acceptor_.async_accept([this](const asio::error_code &error,
                                Protocol::socket peer) {
    if (error) {
      LOG(ERROR) << "AsyncComPlugin accept failed, msg: " << error.message();
    } else {
      auto proxy = EndpointProxy<Protocol>::Create(storage_, std::move(peer));
      proxy->StartRecv();
      StartAccept();
    }
  });
}

void AsyncComPlugin::StartConnect() {}

void AsyncComPlugin::Start() {
  StartAccept();
  timer_.expires_after(std::chrono::seconds(1));
  timer_.async_wait([this](const asio::error_code &error) {
    if (error == asio::error::operation_aborted) {
      return;
    }
    if (error) {
      LOG(ERROR) << "AsyncComPlugin timer failed, msg: " << error.message();
    } else {
      StartConnect();
    }
  });
}

void AsyncComPlugin::Shutdown() {
  timer_.cancel();
  acceptor_.cancel();
}

} // namespace gsched
