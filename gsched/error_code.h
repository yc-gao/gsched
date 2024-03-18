#pragma once

#include <system_error>
#include <type_traits>
namespace gsched {

enum class gsched_errc {
  recv_unkown_msg,
  node_overflow,
  channel_overflow,
};

}

namespace std {

template <>
struct is_error_code_enum<gsched::gsched_errc> : public std::true_type {};

inline std::error_code make_error_code(gsched::gsched_errc e) {
  static class : public error_category {
    const char *name() const noexcept override { return "gsched"; }
    std::string message(int e) const override {
      switch (static_cast<gsched::gsched_errc>(e)) {
      case gsched::gsched_errc::recv_unkown_msg:
        return "recv unknown msg";
      case gsched::gsched_errc::node_overflow:
        return "node overflow";
      case gsched::gsched_errc::channel_overflow:
        return "channel overflow";
      default:
        return "unkown";
      }
    }

  } category;
  return std::error_code(static_cast<int>(e), category);
}

}; // namespace std
