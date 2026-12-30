// The socket calls, each handed to the host by Linux's number: the host reads the addresses, the message headers and the
// options as this C library lays them out, and answers 0 or more or minus an errno.

#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#include <orivon_address.h>
#include "orivon_syscall.h"

#define W(x) ((long long)(unsigned long)(x))
#define I(x) ((long long)(int)(x))
#define CALL(n, a, b, c, d, e, f) __orivon_call(n, a, b, c, d, e, f)
// A call that may wait is a cancellation point: before it, and when it was cut short to end the thread.
#define WAITING(n, a, b, c, d, e, f) \
  ({ pthread_testcancel(); long long answer = CALL(n, a, b, c, d, e, f); if (answer < 0 && errno == EINTR) pthread_testcancel(); answer; })
// As on Linux, a handler with SA_RESTART takes up the call again, except on a socket with a time limit (option).
#define RESTARTING(option, n, a, b, c, d, e, f) \
  ({ int before = __orivon_interrupted(); long long got; \
     do got = WAITING(n, a, b, c, d, e, f); while (got < 0 && errno == EINTR && __orivon_interrupted() == before && !limited(fd, option)); got; })

int __orivon_interrupted(void);

static int limited(int fd, int option) {
  struct timeval limit = {0, 0};
  socklen_t size = sizeof limit;
  int failed = getsockopt(fd, SOL_SOCKET, option, &limit, &size);
  errno = EINTR;
  return !failed && (limit.tv_sec || limit.tv_usec);
}

int socket(int domain, int type, int protocol) {
  return CALL(SYS_socket, I(domain), I(type), I(protocol), 0, 0, 0);
}

int socketpair(int domain, int type, int protocol, int fd[2]) {
  if (__orivon_bad(fd, 2 * sizeof *fd)) return errno = EFAULT, -1;
  return CALL(SYS_socketpair, I(domain), I(type), I(protocol), W(fd), 0, 0);
}

int bind(int fd, const struct sockaddr *address, socklen_t length) {
  return CALL(SYS_bind, I(fd), W(address), W(length), 0, 0, 0);
}

int listen(int fd, int backlog) { return CALL(SYS_listen, I(fd), I(backlog), 0, 0, 0, 0); }

int accept4(int fd, struct sockaddr *restrict address, socklen_t *restrict length, int flags) {
  return RESTARTING(SO_RCVTIMEO, SYS_accept4, I(fd), W(address), W(length), I(flags), 0, 0);
}

int accept(int fd, struct sockaddr *restrict address, socklen_t *restrict length) {
  return accept4(fd, address, length, 0);
}

int connect(int fd, const struct sockaddr *address, socklen_t length) {
  return WAITING(SYS_connect, I(fd), W(address), W(length), 0, 0, 0);
}

int getsockname(int fd, struct sockaddr *restrict address, socklen_t *restrict length) {
  return CALL(SYS_getsockname, I(fd), W(address), W(length), 0, 0, 0);
}

int getpeername(int fd, struct sockaddr *restrict address, socklen_t *restrict length) {
  return CALL(SYS_getpeername, I(fd), W(address), W(length), 0, 0, 0);
}

ssize_t sendto(int fd, const void *buffer, size_t size, int flags, const struct sockaddr *to, socklen_t length) {
  return RESTARTING(SO_SNDTIMEO, SYS_sendto, I(fd), W(buffer), W(size), I(flags), W(to), W(length));
}

ssize_t send(int fd, const void *buffer, size_t size, int flags) { return sendto(fd, buffer, size, flags, 0, 0); }

ssize_t recvfrom(int fd, void *restrict buffer, size_t size, int flags, struct sockaddr *restrict from, socklen_t *restrict length) {
  return RESTARTING(SO_RCVTIMEO, SYS_recvfrom, I(fd), W(buffer), W(size), I(flags), W(from), W(length));
}

ssize_t recv(int fd, void *buffer, size_t size, int flags) { return recvfrom(fd, buffer, size, flags, 0, 0); }

ssize_t sendmsg(int fd, const struct msghdr *message, int flags) {
  return RESTARTING(SO_SNDTIMEO, SYS_sendmsg, I(fd), W(message), I(flags), 0, 0, 0);
}

ssize_t recvmsg(int fd, struct msghdr *message, int flags) {
  return RESTARTING(SO_RCVTIMEO, SYS_recvmsg, I(fd), W(message), I(flags), 0, 0, 0);
}

int sendmmsg(int fd, struct mmsghdr *messages, unsigned int count, unsigned int flags) {
  return WAITING(SYS_sendmmsg, I(fd), W(messages), W(count), I(flags), 0, 0);
}

int recvmmsg(int fd, struct mmsghdr *messages, unsigned int count, unsigned int flags, struct timespec *timeout) {
  return WAITING(SYS_recvmmsg, I(fd), W(messages), W(count), I(flags), W(timeout), 0);
}

// The plain symbol takes the host's own flags, WASI's bits; <sys/socket.h> sends a program to __orivon_shutdown,
// which takes Linux's how (linux_numbers.c). Any other value is refused by the host.
int shutdown(int fd, int how) { return CALL(SYS_shutdown, I(fd), I(how), 0, 0, 0, 0); }

int setsockopt(int fd, int level, int name, const void *value, socklen_t length) {
  return CALL(SYS_setsockopt, I(fd), I(level), I(name), W(value), W(length), 0);
}

int getsockopt(int fd, int level, int name, void *restrict value, socklen_t *restrict length) {
  return CALL(SYS_getsockopt, I(fd), I(level), I(name), W(value), W(length), 0);
}

int sockatmark(int fd) {
  int at = 0;
  return ioctl(fd, SIOCATMARK, &at) < 0 ? -1 : at;
}
