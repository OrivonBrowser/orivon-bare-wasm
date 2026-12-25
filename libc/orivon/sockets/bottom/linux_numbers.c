// socket() and shutdown() as a program writes them, with Linux's numbers, over the plain symbols and their wire ones.
#define _GNU_SOURCE
#include <sys/socket.h>
#include "../../files/bottom/linux_numbers.h"

// The type a socket is asked for, with SOCK_NONBLOCK and SOCK_CLOEXEC where a program adds them.
static int wire_type(int type) {
  int wire = type & ~(L_NONBLOCK | L_CLOEXEC);
  if (type & L_NONBLOCK) wire |= SOCK_NONBLOCK;
  if (type & L_CLOEXEC) wire |= SOCK_CLOEXEC;
  return wire;
}

int __orivon_socket(int domain, int type, int protocol) { return socket(domain, wire_type(type), protocol); }

int __orivon_socketpair(int domain, int type, int protocol, int fd[2]) { return socketpair(domain, wire_type(type), protocol, fd); }

int __orivon_accept4(int fd, struct sockaddr *restrict address, socklen_t *restrict length, int flags) {
  if (flags & ~(L_NONBLOCK | L_CLOEXEC)) {
    errno = EINVAL;
    return -1;
  }
  return accept4(fd, address, length, wire_type(flags));
}

// SHUT_RD, SHUT_WR, SHUT_RDWR are 0, 1, 2; the wire ones are bits, and no bit is EINVAL there as here.
int __orivon_shutdown(int fd, int how) { return shutdown(fd, how >= 0 && how <= 2 ? how + 1 : 0); }
