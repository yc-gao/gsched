#pragma once

constexpr char GSCHED_PREFIX[] = "/tmp/gsched";
constexpr char GSCHED_SERVER_PATH[] = "/tmp/gsched/scheduler.sock";

#define _GSCHED_CAT(x, y) x##y
#define GSCHED_CAT(x, y) _GSCHED_CAT(x, y)

#define GSCHED_NOCOPY(cls)                                                     \
  cls(const cls &) = delete;                                                   \
  cls &operator==(const cls &) = delete;

#define GSCHED_NOMOVE(cls)                                                     \
  cls(cls &&) = delete;                                                        \
  cls &operator==(cls &&) = delete;

#define GSCHED_DECLARE_SINGLETON(cls) static cls *Instance();
#define GSCHED_DEFINE_SINGLETON(cls)                                           \
  cls *cls::Instance() {                                                       \
    static cls inst;                                                           \
    return &inst;                                                              \
  }
