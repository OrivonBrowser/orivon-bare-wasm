// Memory that several programs share. The host keeps it in the arena, a second memory every program of a family sees
// from 3 GiB up, and answers for every address there. In the build with fork a program sees it from its first shared
// mapping on, when its stack is unwound and it goes on in a module rewritten to reach the arena (marker.c says when
// sooner). Without fork it sees it only if it was built to: shmat, shm_open and sem_open bring that along.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <sched.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <unistd.h>
#include <wasi/api.h>
#include <orivon_syscall.h>

extern long __orivon_raw(long, long long, long long, long long, long long, long long, long long);
__attribute__((__visibility__("hidden"))) extern int __orivon_alone(void);

// Whether the host follows the files mapped in this program's own memory: bit 32 of what it has (core/bottom/host_has.c).
extern int __orivon_host_has(int);
_Bool __orivon_follows(void) { return __orivon_host_has(32); }

enum { FOLLOW = 10025, FOLLOW_MOVE = 10026, UNFOLLOW = 10027, FOLLOW_SYNC = 10028, FOLLOW_PROTECT = 10029 };

// Each answers 0 or an errno.
int __orivon_follow(uintptr_t address, size_t length, int fd, off_t offset, int prot, _Bool again) {
  return -__orivon_raw(FOLLOW, address, length, fd, offset, prot, again);
}
int __orivon_follow_move(uintptr_t from, size_t length, uintptr_t to, size_t new_length, off_t offset) {
  return -__orivon_raw(FOLLOW_MOVE, from, length, to, new_length, offset, 0);
}
int __orivon_unfollow(uintptr_t address, size_t length) { return -__orivon_raw(UNFOLLOW, address, length, 0, 0, 0, 0); }
int __orivon_follow_sync(uintptr_t address, size_t length) { return -__orivon_raw(FOLLOW_SYNC, address, length, 0, 0, 0, 0); }
int __orivon_follow_protect(uintptr_t address, size_t length, int prot) {
  return -__orivon_raw(FOLLOW_PROTECT, address, length, prot, 0, 0, 0);
}

enum { SHARED_MAP = 10020, SHARED_UNMAP = 10021, SHARED_SYNC = 10022, SHARED_REMAP = 10023, SHARED_ADVISE = 10024 };
// A memfd the program holds in its own memory: where it lies, and that it lies there no more. OWN_UNMAP takes a mode: the
// host waits for who holds the file and is behind, with the unmapping (0), alone and before it (1), or not at all (2).
enum { OWN_MAP = 10030, OWN_UNMAP = 10031 };
enum { OWN_UNMAP_AND_WAIT = 0, OWN_WAIT_ONLY = 1, OWN_UNMAP_NOW = 2 };

// Set once the host has taken a mapping; and on a thread that has waited, so that it is not waited for under the lock.
static _Bool owns;
static _Thread_local _Bool waited;
// proc_fork's "copy the memory" argument that asks for the arena instead.
#define SHARE_MEMORY 2
#define TMPFS_MAGIC 0x01021994

static long answered(long result) {
  if ((unsigned long)result > -4096UL) {
    errno = -result;
    return -1;
  }
  return result;
}

// Whether a shared mapping that cannot be shared may be the program's own instead: 0 yes, -1 no, with errno set. It may
// only where no other program could tell, or where what is lost is when the changes to a file are seen.
int __orivon_own_mapping(int fd, int prot) {
  static _Bool said, refused;
  struct statfs about;
  struct stat file;
  // A file with a name under /dev/shm is there to be shared and for nothing else. A memfd, which has no name, is often one
  // program's alone.
  int object = fd >= 0 && fstatfs(fd, &about) == 0 && about.f_type == TMPFS_MAGIC && fstat(fd, &file) == 0 && file.st_nlink > 0;
#ifdef __wasm_exception_handling__
  // There is no fork here, so a mapping with no file is seen by threads alone, which see all memory.
  if (fd < 0) return 0;
  int refuse = object;
#else
  int refuse = object || fd < 0 || (prot & PROT_WRITE);
#endif
  if (refuse) {
    static const char why[] = "orivon: mmap(MAP_SHARED) fails: this program did not start with shared memory and cannot take it now (other threads run, or the address is fixed). Build it with __attribute__((export_name(\"__orivon_shared_always\"))) void __orivon_shared_always(void) {}\n";
    if (!refused) write(2, why, sizeof why - 1);
    refused = 1;
    errno = ENOMEM;
    return -1;
  }
  static const char line[] = "orivon: a shared mapping of a file is a copy here: other programs see its changes at msync, not at once, and it does not see theirs\n";
  static const char followed[] = "orivon: a shared mapping of a file is a copy here: programs that read or write the file and this one see each other's changes at once, others that map it only at msync or within a second\n";
  if (!said) write(2, __orivon_follows() ? followed : line, (__orivon_follows() ? sizeof followed : sizeof line) - 1);
  said = 1;
  return 0;
}

// Whether `fd` is a memfd this program is to hold in its own memory, apart from the arena: only a memfd answers about seals.
static int memfd_own(int fd) {
  const char *set = fd < 0 ? 0 : getenv("ORIVON_MEMFD_OWN");
  if (!set || set[0] != '1' || set[1]) return 0;
  int before = errno;
  int is = fcntl(fd, F_GET_SEALS) >= 0;
  errno = before;
  return is;
}

// 0 where the host took it, else why not.
int __orivon_map_own(int fd, void *address, size_t length, long long offset, int flags) {
  long result = __orivon_raw(OWN_MAP, fd, ORIVON_ADDRESS(address), length, offset, flags, 0);
  if ((unsigned long)result <= -4096UL) owns = 1;
  // The mapping goes on as a copy, which no server reads: what is drawn through it stays unseen.
  static _Bool said;
  if (result == -ENOSYS && !said) {
    static const char why[] = "orivon: this host is older than the C library: a memory file passed to a display is a copy here, so windows drawn through shared memory stay empty. Update the browser, or the site's orivon-shim.\n";
    write(2, why, sizeof why - 1);
    said = 1;
  }
  return (unsigned long)result > -4096UL ? -result : 0;
}

void __orivon_unmap_own(void *address, size_t length) {
  (void)__orivon_raw(OWN_UNMAP, ORIVON_ADDRESS(address), length, waited ? OWN_UNMAP_NOW : OWN_UNMAP_AND_WAIT, 0, 0, 0);
}

// Before munmap takes the lock of all mappings: what a server still has to read stays in place, and only this thread
// waits for it. munmap says when it is done.
void __orivon_await_own(void *address, size_t length) {
  if (!owns) return;
  (void)__orivon_raw(OWN_UNMAP, ORIVON_ADDRESS(address), length, OWN_WAIT_ONLY, 0, 0, 0);
  waited = 1;
}

void __orivon_awaited_own(void) { waited = 0; }

#ifndef __wasm_exception_handling__
// A file with a name on disk, mapped to be read through a descriptor that cannot write it.
static int only_read(int fd, int prot) {
  struct statfs about;
  int before = errno;
  int is = fd >= 0 && !(prot & PROT_WRITE) && (fcntl(fd, F_GETFL) & O_ACCMODE) == O_RDONLY &&
           fstatfs(fd, &about) == 0 && about.f_type != TMPFS_MAGIC;
  errno = before;
  return is;
}
#endif

// 2: the program is to hold it in memory of its own and tell the host. 0: mapped at *out. -1: errno says why not. 1: this program cannot reach the arena, so the mapping is its own.
int __orivon_map_shared(void **out, int fd, size_t length, long long offset, int flags, int prot) {
  // A memfd the program holds itself never takes the arena: whoever it is passed to reads it where the program sees it.
  if (memfd_own(fd)) return 2;
#ifdef __wasm_exception_handling__
  // A program without fork has the arena from its start or never. A host that does not follow has to hear of each mapping:
  // it recognises the library's copies by that.
  static _Atomic _Bool own;
  if (own) return __orivon_own_mapping(fd, prot) ? -1 : 1;
#endif
  long result = __orivon_raw(SHARED_MAP, fd, length, offset, flags, prot, 0);
#ifndef __wasm_exception_handling__
  // Taking the arena compiles the whole program again and slows every access from then on. Libraries map the files they
  // only read this way (fontconfig, xkbcommon, the MIME database): those are a copy, as they are once threads run.
  if (result == -ENOSYS && !only_read(fd, prot)) {
    __wasi_pid_t none;
    __wasi_errno_t error;
    // A thread that was joined may not have left the host yet. Alone in the list, the program waits for that; the
    // count only ends the wait of one with threads the list does not know.
    for (int tries = 0; (error = __wasi_proc_fork((__wasi_bool_t)SHARE_MEMORY, &none)) == __WASI_ERRNO_BUSY
         && __orivon_alone() && tries < 100000; tries++)
      (void)__wasi_sched_yield();
    if (error == 0)
      result = __orivon_raw(SHARED_MAP, fd, length, offset, flags, prot, 0);
  }
#endif
  if (result == -ENOSYS) {
#ifdef __wasm_exception_handling__
    own = __orivon_follows();
#endif
    return __orivon_own_mapping(fd, prot) ? -1 : 1;
  }
  if (answered(result) == -1) return -1;
  *out = (void *)result;
  return 0;
}

int __orivon_unmap_shared(void *address, size_t length) {
  return answered(__orivon_raw(SHARED_UNMAP, ORIVON_ADDRESS(address), length, 0, 0, 0, 0));
}

int __orivon_sync_shared(void *address, size_t length, int flags) {
  return answered(__orivon_raw(SHARED_SYNC, ORIVON_ADDRESS(address), length, flags, 0, 0, 0));
}

void *__orivon_remap_shared(void *address, size_t old_length, size_t new_length, int flags) {
  long result = answered(__orivon_raw(SHARED_REMAP, ORIVON_ADDRESS(address), old_length, new_length, flags, 0, 0));
  return result == -1 ? MAP_FAILED : (void *)result;
}

int __orivon_advise_shared(void *address, size_t length, int advice) {
  return answered(__orivon_raw(SHARED_ADVISE, ORIVON_ADDRESS(address), length, advice, 0, 0, 0));
}
