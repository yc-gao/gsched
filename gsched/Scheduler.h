#pragma once
#include <asio.hpp>

#include <memory>

#include "AppConfig.h"
#include "Process.h"

namespace gsched {

namespace {

template <typename T>
class uds_connection : public std::enable_shared_from_this<uds_connection<T>> {

  asio::io_context &io_;
  typename T::socket socket_;
  asio::streambuf rbuf_;

public:
  using pointer = std::shared_ptr<uds_connection<T>>;

  uds_connection(asio::io_context &io) : io_(io), socket_(io_) {}

  void Start() {
    pointer self = this->shared_from_this();
    socket_.async_read_some(rbuf_, [self](const asio::error_code &error,
                                          std::size_t bytes_transferred) {});
  }

  typename T::socket &socket() { return socket_; }

  static std::shared_ptr<uds_connection> Create(asio::io_context &io) {
    return std::make_shared<uds_connection>(io);
  }
};

template <typename T> class uds_server {
  asio::io_context io_;
  typename T::acceptor acceptor_;

public:
  uds_server(typename T::endpoint endpoint)
      : acceptor_(io_, std::move(endpoint)) {}

  void Stop() {}
  int Run() { return 0; }

  void Start() {
    // auto conn = uds_connection<T>::Create(io_);
    // acceptor_.async_accept(
    //     conn->socket(),
    //     [this, conn](const asio::error_code &error) { conn->Start(); });
  }
};

} // namespace

class SchedulerClient {
public:
  SchedulerClient(const std::string &server, const std::string &node) {}
  bool Running() const { return true; }

  void Stop() {}
  int Run() { return 0; }
};

class SchedulerServer {
  asio::io_context io_;
  asio::local::stream_protocol::acceptor acceptor_;

public:
  SchedulerServer(const std::string &endpoint) : acceptor_(io_, endpoint) {}

  int Run() {
    io_.run();
    return 0;
  }

  void Stop() {}
};

class Scheduler {
  const AppConfig &cfg_;
  SchedulerServer server_;

public:
  Scheduler(const AppConfig &cfg) : cfg_(cfg), server_("/tmp/scheduler.sock") {
    // TODO: register event callback
    // server_.OnClient();
  }

  bool LaunchNodes() {
    for (auto &&node : cfg_.Nodes()) {
      Process::Create("gsched_loader", "--scheduler", "tmp/scheduler.sock",
                      "--name", node.Name(), "--library", node.Library());
    }
    return true;
  }

  int Run() { return server_.Run(); }
  void Stop() { server_.Stop(); }
};

} // namespace gsched
