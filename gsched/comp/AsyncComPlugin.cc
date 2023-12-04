#include "AsyncComPlugin.h"

#include "ChannelStorage.h"
#include "gsched/support/logging.h"

namespace gsched {

void AsyncComPlugin::StartAccept() {
  acceptor_.async_accept(
      [this](const asio::error_code &error, Protocol::socket peer) {
        if (error == asio::error::operation_aborted) {
          return;
        }
        if (error) {
          GSCHED_LOG(ERROR)
              << "AsyncComPlugin accept failed, msg: " << error.message();
        } else {
          auto proxy = proxy_type::Create(storage_, std::move(peer));
          proxy->StartRecv();
          StartAccept();
        }
      });
}

void AsyncComPlugin::StartConnect(
    std::function<void(const std::error_code &)> cb, int cur, int retry) {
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
            GSCHED_LOG(INFO)
                << "connection from " << node_ << " to " << onodes_[cur]
                << " on " << GSCHED_PREFIX "/" + onodes_[cur] + ".sock"
                << " failed, retry...";
            timer_.expires_after(std::chrono::milliseconds(100));
            timer_.async_wait(
                [this, cb, cur, retry](const asio::error_code &ec) {
                  if (ec) {
                    GSCHED_LOG(ERROR)
                        << "conection from " << node_ << " to " << onodes_[cur]
                        << " on " << GSCHED_PREFIX "/" + onodes_[cur] + ".sock"
                        << " failed, msg: " << ec.message();
                    cb(ec);
                  } else {
                    StartConnect(std::move(cb), cur, retry - 1);
                  }
                });
          } else {
            GSCHED_LOG(ERROR)
                << "conection from " << node_ << " to " << onodes_[cur]
                << " on " << GSCHED_PREFIX "/" + onodes_[cur] + ".sock"
                << " failed, msg: " << error.message();
            cb(error);
          }
        } else {
          node2proxy_[onodes_[cur]] = proxy;
          StartConnect(std::move(cb), cur + 1);
        }
      });
}

void AsyncComPlugin::Commit(const std::string &channel) {
  auto &&buf = storage_.Buffer(channel);
  if (buf.back_count()) {
    GSCHED_LOG(ERROR) << "commit " << channel << " failed, msg: "
                      << "no slot to store packet";
    return;
  }
  GSCHED_LOG(INFO) << "commit " << channel << " message";

  buf.flip();
  buf.clear();
  for (auto &&dst : onodes_) {
    auto iter = node2proxy_.find(dst);
    if (iter == node2proxy_.end()) {
      GSCHED_LOG(ERROR) << "AsyncComPlugin connection to " << dst
                        << " not established";
    } else {
      buf.back_ref();
      iter->second->Send(
          channel, buf.back(),
          [&buf](const std::error_code &ec) { buf.back_unref(); });
    }
  }
}

void AsyncComPlugin::Start(std::function<void(const std::error_code &)> cb) {
  StartAccept();
  StartConnect(std::move(cb));
}

void AsyncComPlugin::Shutdown(std::function<void(const std::error_code &)> cb) {
  timer_.cancel();
  acceptor_.cancel();
  node2proxy_.clear();
  cb(std::error_code());
}

} // namespace gsched
