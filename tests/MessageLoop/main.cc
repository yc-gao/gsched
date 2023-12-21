#include "gsched/com/MessageLoop.h"
#include "gsched/gsched.h"

#include "boost/asio/io_context.hpp"
#include "boost/asio/local/stream_protocol.hpp"

template <typename Protocol>
class Channel : public gsched::MessageLoop<Protocol, Channel<Protocol>> {
  using base_type = gsched::MessageLoop<Protocol, Channel<Protocol>>;

  using base_type::base_type;

public:
};

template <typename Protocol>
void do_sender(boost::asio::io_context &ctx, char *endpoint) {
  auto loop = Channel<Protocol>::Create(typename Protocol::socket(ctx));
  loop->Socket().async_connect(endpoint,
                               [loop](const boost::system::error_code &ec) {
                                 GSCHED_CHECK(!ec);
                                 int num = 0;
                                 GSCHED_LOG(INFO) << "send num: " << num;
                                 loop->SendRaw(&num, sizeof(num));
                               });
  loop->OnMessage([loop = loop.get()](const void *data, std::size_t size) {
    GSCHED_CHECK(size == sizeof(int)) << "broken message";
    int num = *reinterpret_cast<const int *>(data);
    GSCHED_LOG(INFO) << "recv reply num: " << num;
    if (num < 100) {
      num++;
      GSCHED_LOG(INFO) << "send num: " << num;
      loop->SendRaw(&num, sizeof(num));
    } else {
      loop->Close();
    }
    return true;
  });
  loop->StartRecv();
  ctx.run();
}

template <typename Protocol>
void do_receiver(boost::asio::io_context &ctx, const char *endpoint) {
  typename Protocol::acceptor acceptor(ctx, endpoint);
  acceptor.async_accept([&](const boost::system::error_code &ec,
                            typename Protocol::socket peer) {
    GSCHED_CHECK(!ec) << "accept error: " << ec.message();

    auto loop = Channel<Protocol>::Create(std::move(peer));
    loop->OnMessage([loop = loop.get()](const void *data, std::size_t size) {
      loop->SendRaw(data, size);
      return true;
    });
    loop->OnDisconnect([loop = loop.get()]() { loop->Close(); });
    loop->StartRecv();
  });
  ctx.run();
}

int main(int argc, char *argv[]) {
  gsched::Init(argc, argv);

  boost::asio::io_context ctx;
  if (std::string("sender") == argv[1]) {
    do_sender<boost::asio::local::stream_protocol>(ctx, argv[2]);
  } else if (std::string("receiver") == argv[1]) {
    do_receiver<boost::asio::local::stream_protocol>(ctx, argv[2]);
  }
  return 0;
}
