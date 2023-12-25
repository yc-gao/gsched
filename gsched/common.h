#pragma once

namespace gsched {

constexpr char GSCHED_PREFIX[] = "/tmp/gsched";
constexpr char GSCHED_SERVER_PATH[] = "/tmp/gsched/scheduler.sock";

} // namespace gsched

#define DECLARE_COPY_MOVE_CONSTRUCTOR(cls)                                     \
  cls(const cls &) = default;                                                  \
  cls(cls &&) = default;

#define DECLARE_COPY_MOVE_ASSIGN(cls)                                          \
  cls &operator=(const cls &) = default;                                       \
  cls &operator=(cls &&) = default;

#define DECLARE_COPY_MOVE(cls)                                                 \
  DECLARE_COPY_MOVE_CONSTRUCTOR(cls)                                           \
  DECLARE_COPY_MOVE_ASSIGN(cls)
