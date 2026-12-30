// The numbers a program writes, Linux's, turned into the wire numbers the plain symbols take, and back. These files are built
// with __ORIVON_WIRE, so an O_ or SOCK_ name here is the wire one and Linux's are spelled L_.
#ifndef ORIVON_LINUX_NUMBERS_H
#define ORIVON_LINUX_NUMBERS_H

#include <errno.h>
#include <fcntl.h>

#define L_WRONLY    01
#define L_RDWR      02
#define L_ACCESS    03
#define L_CREAT     0100
#define L_EXCL      0200
#define L_NOCTTY    0400
#define L_TRUNC     01000
#define L_APPEND    02000
#define L_NONBLOCK  04000
#define L_DSYNC     010000
#define L_ASYNC     020000
#define L_DIRECT    040000
#define L_DIRECTORY 0200000
#define L_NOFOLLOW  0400000
#define L_NOATIME   01000000
#define L_CLOEXEC   02000000
#define L_SYNC      04000000 // with L_DSYNC, O_SYNC
#define L_PATH      010000000
#define L_TMPFILE   020000000

// Every flag but the access mode. Bits Linux has no flag for are dropped, as its open() ignores them.
static inline int wire_bits(int linux_flags) {
  static const int pairs[][2] = {
    { L_CREAT, O_CREAT }, { L_EXCL, O_EXCL }, { L_TRUNC, O_TRUNC }, { L_APPEND, O_APPEND }, { L_NONBLOCK, O_NONBLOCK },
    { L_DSYNC, O_DSYNC }, { L_ASYNC, O_ASYNC }, { L_DIRECT, O_DIRECT }, { L_DIRECTORY, O_DIRECTORY }, { L_NOFOLLOW, O_NOFOLLOW },
    { L_NOATIME, O_NOATIME }, { L_NOCTTY, __O_NO_TERMINAL }, { L_CLOEXEC, O_CLOEXEC }, { L_PATH, O_PATH }, { L_TMPFILE, __O_TMPFILE },
  };
  int wire = linux_flags & L_SYNC ? O_SYNC : 0;
  for (unsigned i = 0; i < sizeof pairs / sizeof *pairs; i++)
    if (linux_flags & pairs[i][0]) wire |= pairs[i][1];
  return wire;
}

// open()'s flags: the access mode 0, 1, 2, or 3, which Linux opens for neither and here opens for both.
static inline int wire_flags(int linux_flags) {
  int wire = wire_bits(linux_flags);
  if (linux_flags & L_PATH) return wire;
  int access = linux_flags & L_ACCESS;
  return wire | (access == 0 ? O_RDONLY : access == L_WRONLY ? O_WRONLY : O_RDWR);
}

static inline int linux_flags(int wire) {
  static const int pairs[][2] = {
    { O_APPEND, L_APPEND }, { O_NONBLOCK, L_NONBLOCK }, { O_DSYNC, L_DSYNC }, { O_SYNC, L_SYNC | L_DSYNC }, { O_RSYNC, L_SYNC | L_DSYNC },
    { O_ASYNC, L_ASYNC }, { O_DIRECT, L_DIRECT }, { O_DIRECTORY, L_DIRECTORY }, { O_NOFOLLOW, L_NOFOLLOW }, { O_NOATIME, L_NOATIME },
    { O_PATH, L_PATH }, { __O_TMPFILE, L_TMPFILE },
  };
  int out = wire & O_WRONLY ? (wire & O_RDONLY ? L_RDWR : L_WRONLY) : 0;
  // Neither reading nor writing: a descriptor that only names something.
  if (wire & O_SEARCH) out |= L_PATH;
  for (unsigned i = 0; i < sizeof pairs / sizeof *pairs; i++)
    if (wire & pairs[i][0]) out |= pairs[i][1];
  return out;
}

// The flags of a call that takes only some: 0 and the wire ones in *wire, or -1 with EINVAL for any other bit.
static inline int only(int linux_flags, int taken, int *wire) {
  if (linux_flags & ~taken) {
    errno = EINVAL;
    return -1;
  }
  *wire = wire_bits(linux_flags);
  return 0;
}

#endif
