// poll() and ppoll() as a program writes them, with Linux's numbers in events and revents, over the plain symbols, which
// keep the host's numbers for objects built elsewhere. The library is built with the host's numbers, so Linux's are spelled
// out here.
#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <time.h>

// Linux's number beside the host's: two of Linux's names may mean one of the host's (POLLIN and POLLRDNORM).
static const struct { short linux_bit, wire; } bits[] = {
  { 0x001, POLLIN }, { 0x002, POLLPRI }, { 0x004, POLLOUT }, { 0x008, POLLERR }, { 0x010, POLLHUP },
  { 0x020, POLLNVAL }, { 0x040, POLLIN }, { 0x080, POLLRDBAND }, { 0x100, POLLOUT }, { 0x200, POLLWRBAND },
  { 0x2000, POLLRDHUP },
};
// Told whether or not they were asked for.
#define ALWAYS (0x008 | 0x010 | 0x020)
// Up to this many, the copy is on the stack: poll() is safe in a signal handler, where malloc() is not.
#define ON_STACK 64

static short to_wire(short events) {
  short wire = 0;
  for (size_t i = 0; i < sizeof bits / sizeof *bits; i++)
    if (events & bits[i].linux_bit) wire |= bits[i].wire;
  return wire;
}

static short from_wire(short revents, short asked) {
  short linux_events = 0;
  for (size_t i = 0; i < sizeof bits / sizeof *bits; i++)
    if (revents & bits[i].wire) linux_events |= bits[i].linux_bit;
  return linux_events & (asked | ALWAYS);
}

int __orivon_ppoll(struct pollfd *fds, nfds_t n, const struct timespec *timeout, const sigset_t *mask) {
  struct pollfd small[ON_STACK], *copy = small;
  // Past what the host takes, the plain call answers as it does and reads nothing.
  if (n > 1 << 20) return ppoll(fds, n, timeout, mask);
  if (n > ON_STACK && !(copy = malloc(n * sizeof *copy))) return -1;
  for (nfds_t i = 0; i < n; i++) copy[i] = (struct pollfd){ .fd = fds[i].fd, .events = to_wire(fds[i].events) };
  int found = ppoll(n ? copy : fds, n, timeout, mask);
  int error = errno;
  if (found >= 0)
    for (nfds_t i = 0; i < n; i++) fds[i].revents = from_wire(copy[i].revents, fds[i].events);
  if (copy != small) free(copy);
  errno = error;
  return found;
}

int __orivon_poll(struct pollfd *fds, nfds_t n, int timeout) {
  struct timespec time = { .tv_sec = timeout / 1000, .tv_nsec = timeout % 1000 * 1000000L };
  return __orivon_ppoll(fds, n, timeout < 0 ? 0 : &time, 0);
}
