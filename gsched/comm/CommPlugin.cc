#include "CommPlugin.h"

#include <cstddef>

namespace gsched {

void CommPlugin::DoAccept(std::function<void()> cb, int count) {
  if (count >= inodes_.size()) {
    return;
  }
  acceptor_.async_accept([this, cb = std::move(cb),
                          count](const asio::error_code &ec,
                                 Protocol::socket sock) {
    GSCHED_CHECK(!ec);
    auto proxy = proxy_type::Create(std::move(sock));
    proxy->OnConnect([this, proxy = proxy.get(), cb]() {
      proxy->OnAlloc([this](const std::string &channel, std::size_t size) {
        return channel2buffer_[channel].prepare(size);
      });
      proxy->OnCommit([this](const std::string &channel, auto slice) {
        channel2buffer_[channel].commit(std::move(slice));
      });

      proxy->SendConnect();

      node2proxy_.emplace(proxy->Node(), proxy->shared_from_this());
      if (node2proxy_.size() == inodes_.size() + onodes_.size()) {
        cb();
      }
      return true;
    });
    proxy->OnDisconnect([proxy = proxy.get()]() { proxy->SendDisconnect(); });
    proxy->StartRecv();
    DoAccept(std::move(cb), count + 1);
  });
}

void CommPlugin::DoConnect(std::function<void()> cb, int cur, int retry) {
  if (cur >= onodes_.size()) {
    return;
  }
  GSCHED_CHECK(retry);
  auto proxy = proxy_type::Create(ctx_);
  proxy->Socket().async_connect(
      std::string(GSCHED_PREFIX) + "/" + onodes_[cur] + ".sock",
      [this, node = onodes_[cur], proxy, cb = std::move(cb), cur,
       retry](const asio::error_code &ec) {
        if (!ec) {
          proxy->Node(node);
          proxy->SendNode();
          proxy->SendConnect();
          proxy->OnConnect([this, proxy = proxy.get(), cb]() {
            node2proxy_.emplace(proxy->Node(), proxy->shared_from_this());
            if (node2proxy_.size() == inodes_.size() + onodes_.size()) {
              cb();
            }
            return false;
          });
          proxy->StartRecv();
          DoConnect(std::move(cb), cur + 1);
        } else {
          timer_.expires_after(std::chrono::milliseconds(100));
          timer_.async_wait([this, cb = std::move(cb), cur,
                             retry](const asio::error_code &ec) {
            GSCHED_CHECK(!ec);
            DoConnect(std::move(cb), cur, retry - 1);
          });
        }
      });
}

} // namespace gsched
