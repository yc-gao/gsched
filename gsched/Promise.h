#pragma once
#include <functional>
#include <memory>
#include <system_error>
#include <type_traits>

namespace gsched {

namespace detail {
template <typename T> class Type2Type {};

template <typename = void> class PromiseImpl;

template <>
class PromiseImpl<void>
    : public std::enable_shared_from_this<PromiseImpl<void>> {
  enum Status { NONE = 0, RESOLVED, REJECTED };
  Status status_{NONE};

  std::error_code ec_;

  std::function<void()> resolve_{[]() {}};
  std::function<void(const std::error_code &)> reject_{
      [](const std::error_code &) {}};
  std::function<void()> finally_{[]() {}};

public:
  void Resolve() {
    if (status_) {
      throw std::logic_error("promise resolved or rejected");
    }
    status_ = RESOLVED;
    resolve_();
    finally_();
  }
  void Reject(std::error_code ec) {
    if (status_) {
      throw std::logic_error("promise resolved or rejected");
    }
    ec_ = std::move(ec);
    status_ = REJECTED;
    reject_(ec_);
    finally_();
  }

  template <typename F, typename R = std::invoke_result_t<F>>
  auto Then(F &&f) -> std::shared_ptr<PromiseImpl<R>> {
    return Then(std::forward<F>(f), Type2Type<R>());
  }
  template <typename F>
  auto Then(F &&f, Type2Type<void>) -> std::shared_ptr<PromiseImpl<void>> {
    auto result = std::make_shared<PromiseImpl<void>>();
    resolve_ = [resolve = std::move(resolve_), f = std::forward<F>(f),
                result]() mutable {
      resolve();
      std::forward<F>(f)();
      result->Resolve();
    };
    reject_ = [reject = std::move(reject_), result](const std::error_code &ec) {
      reject(ec);
      result->Reject(ec);
    };
    return result;
  }
  template <typename F, typename R>
  auto Then(F &&f, Type2Type<R>) -> std::shared_ptr<PromiseImpl<R>> {
    auto result = std::make_shared<PromiseImpl<R>>();
    resolve_ = [resolve = std::move(resolve_), f = std::forward<F>(f),
                result]() mutable {
      resolve();
      result->Resolve(std::forward<F>(f)());
    };
    reject_ = [reject = std::move(reject_), result](const std::error_code &ec) {
      reject(ec);
      result->Reject(ec);
    };
    return result;
  }
  template <typename F>
  auto Catch(F &&f) -> std::shared_ptr<PromiseImpl<void>> {
    reject_ = [reject = std::move(reject_),
               f = std::forward<F>(f)](const std::error_code &ec) mutable {
      reject(ec);
      std::forward<F>(f)(ec);
    };
    return this->shared_from_this();
  }
  template <typename F>
  auto Finally(F &&f) -> std::shared_ptr<PromiseImpl<void>> {
    finally_ = [finally = std::move(finally_),
                f = std::forward<F>(f)]() mutable {
      finally();
      std::forward<F>(f)();
    };
    return this->shared_from_this();
  }

  bool Resolved() const { return status_ == RESOLVED; }
  bool Rejected() const { return status_ == REJECTED; }
};

template <typename T>
class PromiseImpl : public std::enable_shared_from_this<PromiseImpl<T>> {
  enum Status { NONE = 0, RESOLVED, REJECTED };
  Status status_{NONE};

  std::unique_ptr<T> data_;
  std::error_code ec_;

  std::function<void(const T &)> resolve_{[](const T &) {}};
  std::function<void(const std::error_code &)> reject_{
      [](const std::error_code &) {}};
  std::function<void()> finally_{[]() {}};

public:
  void Resolve(const T &val) {
    if (status_) {
      throw std::logic_error("promise resolved or rejected");
    }
    Resolve(T(val));
  }

  void Resolve(T &&val) {
    if (status_) {
      throw std::logic_error("promise resolved or rejected");
    }
    data_ = std::make_unique<T>(std::move(val));
    status_ = RESOLVED;
    resolve_(*data_);
    finally_();
  }
  void Reject(std::error_code ec) {
    if (status_) {
      throw std::logic_error("promise resolved or rejected");
    }
    ec_ = std::move(ec);
    status_ = REJECTED;
    reject_(ec_);
    finally_();
  }

  template <typename F, typename R = std::invoke_result_t<F, T>>
  auto Then(F &&f) -> std::shared_ptr<PromiseImpl<R>> {
    return Then(std::forward<F>(f), Type2Type<R>());
  }
  template <typename F>
  auto Then(F &&f, Type2Type<void>) -> std::shared_ptr<PromiseImpl<void>> {
    auto result = std::make_shared<PromiseImpl<void>>();
    resolve_ = [resolve = std::move(resolve_), f = std::forward<F>(f),
                result](const T &val) mutable {
      resolve(val);
      std::forward<F>(f)(val);
      result->Resolve();
    };
    reject_ = [reject = std::move(reject_), result](const std::error_code &ec) {
      reject(ec);
      result->Reject(ec);
    };
    return result;
  }
  template <typename F, typename R>
  auto Then(F &&f, Type2Type<R>) -> std::shared_ptr<PromiseImpl<R>> {
    auto result = std::make_shared<PromiseImpl<R>>();
    resolve_ = [resolve = std::move(resolve_), f = std::forward<F>(f),
                result](const T &val) mutable {
      resolve(val);
      result->Resolve(std::forward<F>(f)(val));
    };
    reject_ = [reject = std::move(reject_), result](const std::error_code &ec) {
      reject(ec);
      result->Reject(ec);
    };
    return result;
  }

  template <typename F> auto Catch(F &&f) -> std::shared_ptr<PromiseImpl<T>> {
    reject_ = [reject = std::move(reject_),
               f = std::forward<F>(f)](const std::error_code &ec) mutable {
      reject(ec);
      std::forward<F>(f)(ec);
    };
    return this->shared_from_this();
  }
  template <typename F> auto Finally(F &&f) -> std::shared_ptr<PromiseImpl<T>> {
    finally_ = [finally = std::move(finally_),
                f = std::forward<F>(f)]() mutable {
      finally();
      std::forward<F>(f)();
    };
    return this->shared_from_this();
  }

  bool Resolved() const { return status_ == RESOLVED; }
  bool Rejected() const { return status_ == REJECTED; }
};

} // namespace detail

template <typename = void> class Promise;

template <> class Promise<void> {
  std::shared_ptr<detail::PromiseImpl<void>> impl_;

public:
  Promise() : Promise(std::make_shared<detail::PromiseImpl<void>>()) {}
  Promise(const Promise &) = default;
  Promise(Promise &&) = default;
  Promise &operator=(const Promise &) = default;
  Promise &operator=(Promise &&) = default;

  Promise(std::shared_ptr<detail::PromiseImpl<void>> impl)
      : impl_(std::move(impl)) {}

  void Resolve() { impl_->Resolve(); }
  void Reject(const std::error_code &ec) { impl_->Reject(ec); }

  template <typename F, typename R = std::invoke_result_t<F>>
  auto Then(F &&f) -> Promise<R> {
    return {impl_->Then(std::forward<F>(f))};
  }
  template <typename F> auto Catch(F &&f) -> Promise<void> {
    return {impl_->Catch(std::forward<F>(f))};
  }
  template <typename F> auto Finally(F &&f) -> Promise<void> {
    return {impl_->Finally(std::forward<F>(f))};
  }

  bool Resolved() const { return impl_->Resolved(); }
  bool Rejected() const { return impl_->Rejected(); }

  friend Promise operator+(Promise a, Promise b) {
    Promise r;
    a.Then([r, b = b.impl_->weak_from_this()]() mutable {
      if (b.lock()->Resolved()) {
        r.Resolve();
      }
    });
    b.Then([r, a = a.impl_->weak_from_this()]() mutable {
      if (a.lock()->Resolved()) {
        r.Resolve();
      }
    });
    return r;
  }
};

template <typename T> class Promise {
  std::shared_ptr<detail::PromiseImpl<T>> impl_;

public:
  Promise() : Promise(std::make_shared<detail::PromiseImpl<T>>()) {}
  Promise(const Promise &) = default;
  Promise(Promise &&) = default;
  Promise &operator=(const Promise &) = default;
  Promise &operator=(Promise &&) = default;

  Promise(std::shared_ptr<detail::PromiseImpl<T>> impl)
      : impl_(std::move(impl)) {}

  void Resolve(T val) { impl_->Resolve(std::move(val)); }
  void Reject(const std::error_code &ec) { impl_->Reject(ec); }

  template <typename F, typename R = std::invoke_result_t<F, T>>
  auto Then(F &&f) -> Promise<R> {
    return {impl_->Then(std::forward<F>(f))};
  }
  template <typename F> auto Catch(F &&f) -> Promise<T> {
    return {impl_->Catch(std::forward<F>(f))};
  }
  template <typename F> auto Finally(F &&f) -> Promise<T> {
    return {impl_->Finally(std::forward<F>(f))};
  }
};

} // namespace gsched
