#pragma once
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <unistd.h>

#include <memory>

#include "gsched/logging.h"

namespace gsched {
namespace util {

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

struct ShmUtil {
  static std::shared_ptr<void> Create(const char *name, std::size_t size) {
    int oflags = O_RDWR | O_CREAT;
    mode_t mode = 0777;
    int mprot = PROT_READ | PROT_WRITE;

    int fd = -1;
    void *addr = MAP_FAILED;

    fd = shm_open(name, oflags, mode);
    if (fd < 0) {
      GSCHED_ERROR << "shm_open shm failed, name: " << name;
      goto err_out;
    }
    if (ftruncate(fd, size)) {
      GSCHED_ERROR << "ftruncate shm failed, size: " << size;
      goto truncate_err;
    }

    addr = mmap(0, size, mprot, MAP_SHARED, fd, 0);
    if (addr == MAP_FAILED) {
      GSCHED_ERROR << "mmap shm failed";
      goto map_err;
    }

    return std::shared_ptr<void>(
        addr, [path = std::string(name), size, oflags](void *addr) {
          munmap(addr, size);
          if (oflags | O_CREAT) {
            shm_unlink(path.c_str());
          }
        });
  map_err:
  truncate_err:
    if (oflags | O_CREAT) {
      shm_unlink(name);
    }
  err_out:
    return nullptr;
  }

  static std::shared_ptr<void> Attach(const char *name, std::size_t size,
                                      bool readonly = false) {
    int oflags = readonly ? O_RDONLY : O_RDWR;
    mode_t mode = 0777;
    int mprot = readonly ? PROT_READ : (PROT_READ | PROT_WRITE);

    int fd = -1;
    void *addr = MAP_FAILED;

    fd = shm_open(name, oflags, mode);
    if (fd < 0) {
      GSCHED_ERROR << "shm_open shm failed, name: " << name;
      goto err_out;
    }

    addr = mmap(0, size, mprot, MAP_SHARED, fd, 0);
    if (addr == MAP_FAILED) {
      GSCHED_ERROR << "mmap shm failed";
      goto map_err;
    }

    return std::shared_ptr<void>(addr, [path = std::string(name), size](
                                           void *addr) { munmap(addr, size); });
  map_err:
  err_out:
    return nullptr;
  }
};

} // namespace util
} // namespace gsched
