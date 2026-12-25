// syscall(2)'s calls on memory, which the library lays out itself.
#define _GNU_SOURCE
#include <errno.h>
#include <stddef.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "syscall.h"
#include "syscall_table.h"
#undef syscall

// shmat makes the program one that shares memory, which the host starts slower. So the references are weak: the raw call
// has them only where the program links them itself. They are called through pointers, because where the whole library is
// linked the host reads the program's code for a direct call of them.
extern weak __typeof__(shmat) shmat;
extern weak __typeof__(shmdt) shmdt;
static __typeof__(shmat) *volatile attach = shmat;
static __typeof__(shmdt) *volatile detach = shmdt;

static long fail(int error) {
  errno = error;
  return -1;
}

static long map(va_list *ap) {
  void *address = NEXT(void *);
  size_t length = NEXT(size_t);
  int protection = NEXT(int), flags = NEXT(int), fd = NEXT(int);
  // An anonymous mapping has no offset to read, and programs pass a plain 0 for it.
  off_t offset = flags & MAP_ANONYMOUS ? 0 : NEXT(off_t);
  void *made = mmap(address, length, protection, flags, fd, offset);
  return made == MAP_FAILED ? -1 : (long)made;
}

// The raw call answers the break it left, the old one where it could not move it, and sets no errno.
static long program_break(va_list *ap) {
  void *wanted = NEXT(void *);
  int before = errno;
  if (wanted && brk(wanted) != 0) errno = before;
  return (long)sbrk(0);
}

static long keys(long number, va_list *ap) {
  if (number == SYS_pkey_mprotect) {
    void *address = NEXT(void *);
    size_t length = NEXT(size_t);
    int protection = NEXT(int);
    return NEXT(int) == -1 ? mprotect(address, length, protection) : fail(EINVAL);
  }
  // As on a processor with no protection keys.
  return fail(number == SYS_pkey_alloc ? ENOSPC : EINVAL);
}

hidden int __orivon_sys_memory(long number, va_list *ap, long *result) {
  switch (number) {
    case SYS_mmap: *result = map(ap); break;
    case SYS_brk: *result = program_break(ap); break;
    case SYS_pkey_mprotect: case SYS_pkey_alloc: case SYS_pkey_free: *result = keys(number, ap); break;
    case SYS_mremap: {
      void *old = NEXT(void *);
      size_t before = NEXT(size_t), after = NEXT(size_t);
      int flags = NEXT(int);
      void *made = flags & MREMAP_FIXED ? mremap(old, before, after, flags, NEXT(void *)) : mremap(old, before, after, flags);
      *result = made == MAP_FAILED ? -1 : (long)made;
      break;
    }
    case SYS_shmat: {
      int id = NEXT(int);
      const void *address = NEXT(const void *);
      int flags = NEXT(int);
      __typeof__(shmat) *call = attach;
      // A program that links neither shares no memory, and the host answers for it: EINVAL for no such segment.
      *result = call ? (long)call(id, address, flags) : __syscall_ret(__orivon_raw(SYS_shmat, id, (unsigned)address, flags, 0, 0, 0));
      break;
    }
    case SYS_shmdt: {
      const void *address = NEXT(const void *);
      __typeof__(shmdt) *call = detach;
      *result = call ? call(address) : __syscall_ret(__orivon_raw(SYS_shmdt, (unsigned)address, 0, 0, 0, 0, 0));
      break;
    }
    case SYS_munmap: case SYS_mlock: case SYS_munlock: {
      void *address = NEXT(void *);
      size_t length = NEXT(size_t);
      *result = number == SYS_munmap ? munmap(address, length) : number == SYS_mlock ? mlock(address, length) : munlock(address, length);
      break;
    }
    case SYS_mprotect: case SYS_msync: case SYS_madvise: case SYS_mlock2: {
      void *address = NEXT(void *);
      size_t length = NEXT(size_t);
      int flags = NEXT(int);
      *result = number == SYS_mprotect ? mprotect(address, length, flags)
        : number == SYS_msync ? msync(address, length, flags)
        : number == SYS_madvise ? madvise(address, length, flags)
        : mlock2(address, length, flags);
      break;
    }
    case SYS_mincore: {
      void *address = NEXT(void *);
      size_t length = NEXT(size_t);
      *result = mincore(address, length, NEXT(unsigned char *));
      break;
    }
    case SYS_mlockall: *result = mlockall(NEXT(int)); break;
    case SYS_munlockall: *result = munlockall(); break;
    default:
      return 0;
  }
  return 1;
}
