#include "AsyncComPlugin.h"

#include "ChannelStorage.h"
#include "EndpointProxy.h"
#include "gsched/logging.h"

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
