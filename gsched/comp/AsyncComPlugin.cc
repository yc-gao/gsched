#include "AsyncComPlugin.h"

#include "ChannelStorage.h"
#include "gsched/logging.h"

namespace gsched {

void AsyncComPlugin::StartAccept() {
  acceptor_.async_accept([this](const asio::error_code &error,
                                Protocol::socket peer) {
    if (error == asio::error::operation_aborted) {
      return;
    }
    if (error) {
      LOG(ERROR) << "AsyncComPlugin accept failed, msg: " << error.message();
    } else {
      auto proxy = proxy_type::Create(storage_, std::move(peer));
      proxy->StartRecv();
      StartAccept();
    }
  });
}

void AsyncComPlugin::StartConnect() {
  for (auto &&entry : conn_cfg_.conns) {
    if (entry.src == node_) {
      for (auto &&dst : entry.dst) {
        if (!endpoint2proxy_.count(dst)) {
          auto proxy = proxy_type::Create(storage_, Protocol::socket(ctx_));
          endpoint2proxy_[dst] = proxy;
          proxy->Socket().async_connect(
              GSCHED_PREFIX "/" + dst + ".sock",
              [this, proxy](const asio::error_code &error) {
                if (error) {
                  LOG(ERROR)
                      << "connect failed, waiting for node to startup...";
                }
              });
        }
      }
    }
  }
}

void AsyncComPlugin::Start(std::function<void(std::error_code)> cb) {
  StartAccept();
  // TODO: speed up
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
  cb(std::error_code());
}

void AsyncComPlugin::Shutdown(std::function<void(std::error_code)> cb) {
  timer_.cancel();
  acceptor_.cancel();
}

void AsyncComPlugin::Commit(const std::string &channel) {
  auto &&buf = storage_.Buffer(channel);
  if (buf.back_count()) {
    LOG(ERROR) << "not slot to store packet, skip send";
    return;
  }
  buf.flip();
  buf.clear();
  for (auto &&item : conn_cfg_.conns) {
    if (item.channel == channel && item.src == node_) {
      for (auto &&dst : item.dst) {
        auto iter = endpoint2proxy_.find(dst);
        if (iter == endpoint2proxy_.end()) {
          LOG(ERROR) << "AsyncComPlugin connection to " << dst
                     << " not established";
        } else {
          iter->second->Send(channel);
        }
      }
    }
  }
}

} // namespace gsched
