#include "gsched/gsched.h"
#include "gsched/utils/MessageLoop.h"

#include "boost/asio/io_context.hpp"
#include "boost/asio/local/stream_protocol.hpp"

template <typename Protocol>
void do_sender(boost::asio::io_context &ctx, char *endpoint) {
  auto loop =
      gsched::MessageLoop<Protocol>::Create(typename Protocol::socket(ctx));
  loop->Socket().async_connect(endpoint,
                               [loop](const boost::system::error_code &ec) {
                                 GSCHED_CHECK(!ec);
                                 GSCHED_LOG(INFO) << "send num: " << 0;
                                 loop->Send(0);
                               });
  loop->OnMessage([loop = loop.get()](const void *data, std::size_t size) {
    GSCHED_CHECK(size == sizeof(int)) << "broken message";
    int num = *reinterpret_cast<const int *>(data);
    GSCHED_LOG(INFO) << "recv reply num: " << num;
    if (num < 100) {
      num++;
      GSCHED_LOG(INFO) << "send num: " << num;
      loop->Send(num);
    } else {
      loop->Close();
    }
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

    auto loop = gsched::MessageLoop<Protocol>::Create(std::move(peer));
    loop->OnMessage([loop = loop.get()](const void *data, std::size_t size) {
      loop->SendRaw(data, size);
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
