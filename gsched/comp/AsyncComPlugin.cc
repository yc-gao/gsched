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

void AsyncComPlugin::StartConnect(std::function<void(std::error_code)> cb,
                                  int cur, int retry) {
  if (cur == onodes_.size()) {
    cb(std::error_code());
    return;
  }
  auto proxy = proxy_type::Create(storage_, Protocol::socket(ctx_));
  proxy->Socket().async_connect(
      GSCHED_PREFIX "/" + onodes_[cur] + ".sock",
      [this, cb, cur, retry, proxy](const asio::error_code &error) {
        if (error) {
          if (retry) {
            timer_.expires_after(std::chrono::milliseconds(100));
            timer_.async_wait(
                [this, cb, cur, retry](const asio::error_code &ec) {
                  if (ec) {
                    cb(ec);
                  } else {
                    StartConnect(std::move(cb), cur, retry - 1);
                  }
                });
          } else {
            cb(error);
          }
        } else {
          node2proxy_[onodes_[cur]] = proxy;
          StartConnect(std::move(cb), cur + 1);
        }
      });
}

void AsyncComPlugin::Start(std::function<void(std::error_code)> cb) {
  StartAccept();
  StartConnect(std::move(cb));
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
        auto iter = node2proxy_.find(dst);
        if (iter == node2proxy_.end()) {
          LOG(ERROR) << "AsyncComPlugin connection to " << dst
                     << " not established";
        } else {
          iter->second->StartSend(channel);
        }
      }
    }
  }
}

} // namespace gsched
