#pragma once
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <unistd.h>

#include <memory>

#include "gsched/logging.h"

namespace gsched {
namespace util {

void ShmDestroy(const std::string name) { shm_unlink(name.c_str()); }

template <typename T = void>
std::shared_ptr<T> ShmCreate(const std::string name, std::size_t size,
                             int flags = O_RDWR | O_CREAT | O_EXCL,
                             mode_t mode = 0777,
                             int mprot = PROT_READ | PROT_WRITE) {
  int fd = -1;
  void *addr = MAP_FAILED;

  fd = shm_open(name.c_str(), flags, mode);
  if (fd < 0) {
    goto err_out;
  }
  if (ftruncate(fd, size) == -1) {
    goto truncate_err;
  }

  addr = mmap(0, size, mprot, MAP_SHARED, fd, 0);
  if (addr == MAP_FAILED) {
    goto map_err;
  }

  return std::shared_ptr<T>(addr, [name, size](void *addr) {
    munmap(addr, size);
    shm_unlink(name.c_str());
  });
map_err:
truncate_err:
  shm_unlink(name.c_str());
err_out:
  return nullptr;
}

template <typename T = void>
std::shared_ptr<T> ShmAttach(const std::string name, std::size_t size,
                             int flags = O_RDWR, mode_t mode = 0777,
                             int mprot = PROT_READ | PROT_WRITE) {
  int fd = -1;
  void *addr = MAP_FAILED;

  fd = shm_open(name.c_str(), flags, mode);
  if (fd < 0) {
    goto err_out;
  }
  addr = mmap(0, size, mprot, MAP_SHARED, fd, 0);
  if (addr == MAP_FAILED) {
    goto map_err;
  }

  return std::shared_ptr<T>(addr,
                            [name, size](void *addr) { munmap(addr, size); });
map_err:
err_out:
  return nullptr;
}

} // namespace util
} // namespace gsched
