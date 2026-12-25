// shmat and shmdt. A program that links shmat shares memory, so it says so from the start.
#include <errno.h>
#include <sys/shm.h>
#include <unistd.h>
#include <orivon_syscall.h>
#include <wasi/api.h>

void __orivon_shared(void);
extern long __orivon_raw(long, long long, long long, long long, long long, long long, long long);

static long answered(long result) {
  if ((unsigned long)result > -4096UL) {
    errno = -result;
    return -1;
  }
  return result;
}

void *shmat(int id, const void *address, int flags) {
  __orivon_shared();
  long result = __orivon_raw(196, id, ORIVON_ADDRESS(address), flags, 0, 0, 0);
#ifndef __wasm_exception_handling__
  // One linked to load libraries is judged by its own code, so a library's call finds it without the arena: it takes
  // it now, as at a first shared mapping.
  if (result == -ENOSYS) {
    __wasi_pid_t none;
    if (__wasi_proc_fork((__wasi_bool_t)2, &none) == 0) result = __orivon_raw(196, id, ORIVON_ADDRESS(address), flags, 0, 0, 0);
  }
#endif
  static _Bool said;
  if ((unsigned long)result <= -4096UL && (flags & SHM_RDONLY) && !said) {
    static const char line[] = "orivon: a segment attached with SHM_RDONLY takes writes here: they do not fault\n";
    write(2, line, sizeof line - 1);
    said = 1;
  }
  return (void *)answered(result);
}

int shmdt(const void *address) {
  return answered(__orivon_raw(197, ORIVON_ADDRESS(address), 0, 0, 0, 0, 0));
}
