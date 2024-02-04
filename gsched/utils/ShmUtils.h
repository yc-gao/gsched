#pragma once
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <unistd.h>

#include <memory>

#include "gsched/logging.h"

namespace gsched {
namespace util {

struct ShmUtil {
  static std::shared_ptr<void> Create(const char *name, std::size_t size,
                                      int oflags, mode_t mode, int mprot) {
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

  static std::shared_ptr<void> Create(const char *name, std::size_t size) {
    return Create(name, size, O_RDWR | O_CREAT, 0777, PROT_READ | PROT_WRITE);
  }

  static std::shared_ptr<void> Attach(const char *name, std::size_t size,
                                      bool readonly = false) {
    return Create(name, size, readonly ? O_RDONLY : O_RDWR, 0777,
                  readonly ? PROT_READ : (PROT_READ | PROT_WRITE));
  }
};

} // namespace util
} // namespace gsched
