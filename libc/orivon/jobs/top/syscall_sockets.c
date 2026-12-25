// syscall(2)'s socket calls, through the library's own.
#define _GNU_SOURCE
#include <sys/socket.h>
#include <sys/syscall.h>
#include "syscall_table.h"

static long names(long number, va_list *ap) {
  int fd = NEXT(int);
  struct sockaddr *address = NEXT(struct sockaddr *);
  if (number == SYS_bind || number == SYS_connect) {
    socklen_t length = NEXT(socklen_t);
    return number == SYS_bind ? bind(fd, address, length) : connect(fd, address, length);
  }
  socklen_t *length = NEXT(socklen_t *);
  if (number == SYS_accept) return accept(fd, address, length);
  if (number == SYS_getsockname) return getsockname(fd, address, length);
  if (number == SYS_getpeername) return getpeername(fd, address, length);
  return accept4(fd, address, length, NEXT(int));
}

static long bytes(long number, va_list *ap) {
  int fd = NEXT(int);
  if (number == SYS_sendmsg) {
    const struct msghdr *message = NEXT(const struct msghdr *);
    return sendmsg(fd, message, NEXT(int));
  }
  if (number == SYS_recvmsg) {
    struct msghdr *message = NEXT(struct msghdr *);
    return recvmsg(fd, message, NEXT(int));
  }
  if (number == SYS_sendmmsg || number == SYS_recvmmsg) {
    struct mmsghdr *messages = NEXT(struct mmsghdr *);
    unsigned count = NEXT(unsigned), flags = NEXT(unsigned);
    if (number == SYS_sendmmsg) return sendmmsg(fd, messages, count, flags);
    return recvmmsg(fd, messages, count, flags, NEXT(struct timespec *));
  }
  void *data = NEXT(void *);
  size_t length = NEXT(size_t);
  int flags = NEXT(int);
  struct sockaddr *address = NEXT(struct sockaddr *);
  if (number == SYS_sendto) return sendto(fd, data, length, flags, address, NEXT(socklen_t));
  return recvfrom(fd, data, length, flags, address, NEXT(socklen_t *));
}

hidden int __orivon_sys_sockets(long number, va_list *ap, long *result) {
  switch (number) {
    case SYS_socket: {
      int domain = NEXT(int), type = NEXT(int);
      *result = socket(domain, type, NEXT(int));
      break;
    }
    case SYS_socketpair: {
      int domain = NEXT(int), type = NEXT(int), protocol = NEXT(int);
      *result = socketpair(domain, type, protocol, NEXT(int *));
      break;
    }
    case SYS_listen: {
      int fd = NEXT(int);
      *result = listen(fd, NEXT(int));
      break;
    }
    case SYS_shutdown: {
      int fd = NEXT(int);
      *result = shutdown(fd, NEXT(int));
      break;
    }
    case SYS_setsockopt: {
      int fd = NEXT(int), level = NEXT(int), name = NEXT(int);
      const void *value = NEXT(const void *);
      *result = setsockopt(fd, level, name, value, NEXT(socklen_t));
      break;
    }
    case SYS_getsockopt: {
      int fd = NEXT(int), level = NEXT(int), name = NEXT(int);
      void *value = NEXT(void *);
      *result = getsockopt(fd, level, name, value, NEXT(socklen_t *));
      break;
    }
    case SYS_bind: case SYS_connect: case SYS_accept: case SYS_accept4: case SYS_getsockname: case SYS_getpeername:
      *result = names(number, ap);
      break;
    case SYS_sendto: case SYS_recvfrom: case SYS_sendmsg: case SYS_recvmsg: case SYS_sendmmsg: case SYS_recvmmsg:
      *result = bytes(number, ap);
      break;
    default:
      return 0;
  }
  return 1;
}
