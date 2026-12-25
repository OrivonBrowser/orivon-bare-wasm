// Changing the real, effective and saved ids, and `statx`. musl's own setters go round every thread; here the host
// keeps the ids of the whole process.
#define _GNU_SOURCE
#include <sys/stat.h>
#include <unistd.h>

#include "syscall.h"

int setreuid(uid_t real, uid_t effective) { return syscall(SYS_setreuid, real, effective); }
int setregid(gid_t real, gid_t effective) { return syscall(SYS_setregid, real, effective); }
int setresuid(uid_t real, uid_t effective, uid_t saved) { return syscall(SYS_setresuid, real, effective, saved); }
int setresgid(gid_t real, gid_t effective, gid_t saved) { return syscall(SYS_setresgid, real, effective, saved); }

int statx(int dirfd, const char *restrict path, int flags, unsigned mask, struct statx *restrict buf) {
  // The last argument asks for Linux's S_IF numbers (__ORIVON_LINUX_TYPES, orivon_syscall.h).
  return syscall(SYS_statx, dirfd, path, flags, mask, buf, 1);
}

// Nothing raises what a program may do when it starts.
int issetugid(void) { return 0; }
