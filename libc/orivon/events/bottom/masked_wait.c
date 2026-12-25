// The waits that take a signal mask (`ppoll`, `pselect`, `epoll_pwait`) and those built on them. There is no kernel to
// swap the mask, so it is done here: a signal the new mask lets through ends the wait with EINTR, whether it was pending
// before or comes during it, and one that no handler runs for does not end it.
#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/select.h>
#include <sys/time.h>
#include <time.h>
#include <orivon_syscall.h>

// Counts the handlers this thread has run (sigaction.c).
extern __thread volatile int __sig_caught;

typedef int wait_once(void *arg, const struct timespec *left);

static const struct timespec *left_of(const struct timespec *end, struct timespec *left) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  left->tv_sec = end->tv_sec - now.tv_sec;
  left->tv_nsec = end->tv_nsec - now.tv_nsec;
  if (left->tv_nsec < 0) { left->tv_nsec += 1000000000; left->tv_sec--; }
  if (left->tv_sec < 0) { left->tv_sec = 0; left->tv_nsec = 0; }
  return left;
}

static int masked_wait(wait_once *once, void *arg, const struct timespec *timeout, const sigset_t *mask) {
  struct timespec end, left;
  if (timeout) {
    if (timeout->tv_sec < 0 || timeout->tv_nsec < 0 || timeout->tv_nsec >= 1000000000) { errno = EINVAL; return -1; }
    clock_gettime(CLOCK_MONOTONIC, &end);
    end.tv_sec += timeout->tv_sec;
    end.tv_nsec += timeout->tv_nsec;
    if (end.tv_nsec >= 1000000000) { end.tv_nsec -= 1000000000; end.tv_sec++; }
  }
  // Each of these waits is a cancellation point, before it and when it was cut short to end the thread.
  pthread_testcancel();
  sigset_t old, pending;
  int caught = __sig_caught;
  if (mask) {
    sigpending(&pending);  // hands over what the host holds, so that the new mask sees it
    caught = __sig_caught;
    pthread_sigmask(SIG_SETMASK, mask, &old);
  }
  int result = -1, error = EINTR;
  for (;;) {
    // Reading the clock takes signals too, so the count is looked at after it: a handler that ran while the time
    // left was worked out ends the wait, which would else sleep on with nothing left to wake it.
    if (timeout) left_of(&end, &left);
    if (__sig_caught != caught) break;
    result = once(arg, timeout ? &left : 0);
    error = errno;
    if (result >= 0 || error != EINTR) break;
    pthread_testcancel();
  }
  if (mask) pthread_sigmask(SIG_SETMASK, &old, 0);
  errno = error;
  return result;
}

struct polled { struct pollfd *fds; nfds_t n; };

static int poll_once(void *arg, const struct timespec *left) {
  struct polled *p = arg;
  return __orivon_call(73, ORIVON_ADDRESS(p->fds), p->n, ORIVON_ADDRESS(left), 0, 0, 0);
}

int ppoll(struct pollfd *fds, nfds_t n, const struct timespec *timeout, const sigset_t *mask) {
  struct polled p = { fds, n };
  return masked_wait(poll_once, &p, timeout, mask);
}

int poll(struct pollfd *fds, nfds_t n, int timeout) {
  struct timespec time = { .tv_sec = timeout / 1000, .tv_nsec = timeout % 1000 * 1000000L };
  return ppoll(fds, n, timeout < 0 ? 0 : &time, 0);
}

// What makes a descriptor ready in each of the three sets, as Linux's `select` has it.
#define SELECT_READ (POLLIN | POLLHUP | POLLERR)
#define SELECT_WRITE (POLLOUT | POLLERR)

static short ready_for(short events) { return events == POLLIN ? SELECT_READ : events == POLLOUT ? SELECT_WRITE : POLLPRI; }

// Waits until one of the entries, each asking for one set's event, is ready. Those that are keep their `revents`.
static int wait_sets(struct pollfd *fds, nfds_t count, const struct timespec *timeout, const sigset_t *mask) {
  struct polled p = { fds, count };
  int found, chosen = 0;
  do {
    found = masked_wait(poll_once, &p, timeout, mask);
    if (found < 0) return -1;
    for (nfds_t i = 0; i < count; i++) {
      if (fds[i].revents & POLLNVAL) { errno = EBADF; return -1; }
      if (fds[i].revents & ready_for(fds[i].events)) chosen++;
      // A hang-up of one asked only for writing makes it ready in no set: it is left out and the wait goes on.
      else if (fds[i].revents) fds[i].fd = -1;
    }
  } while (found > 0 && chosen == 0);
  return chosen;
}

static const short SET_EVENT[3] = { POLLIN, POLLOUT, POLLPRI };

int pselect(int nfds, fd_set *restrict read, fd_set *restrict write, fd_set *restrict except,
            const struct timespec *restrict timeout, const sigset_t *restrict mask) {
  if (nfds < 0) { errno = EINVAL; return -1; }
  fd_set *sets[3] = { read, write, except };
  nfds_t most = 0;
  for (int s = 0; s < 3; s++)
    for (int fd = 0; sets[s] && fd < nfds; fd++) most += FD_ISSET(fd, sets[s]);
  struct pollfd fds[most + 1];
  nfds_t count = 0;
  for (int s = 0; s < 3; s++)
    for (int fd = 0; sets[s] && fd < nfds; fd++)
      if (FD_ISSET(fd, sets[s])) fds[count++] = (struct pollfd){ .fd = fd, .events = SET_EVENT[s] };
  int chosen = wait_sets(fds, count, timeout, mask);
  if (chosen < 0) return -1;
  // As Linux: the whole words that hold the first `nfds` bits are written, whatever size the program gave the set.
  for (int s = 0; s < 3; s++)
    if (sets[s]) memset(sets[s], 0, (nfds + NFDBITS - 1) / NFDBITS * sizeof(fd_mask));
  for (nfds_t i = 0; i < count && chosen; i++)
    if (fds[i].revents & ready_for(fds[i].events))
      FD_SET(fds[i].fd, sets[fds[i].events == POLLIN ? 0 : fds[i].events == POLLOUT ? 1 : 2]);
  return chosen;
}

// The `fd_set` of an earlier sysroot, a list, which objects built with it pass to the plain names.
struct listed_set { size_t n; int fds[FD_SETSIZE]; };

static int listed_pselect(int nfds, struct listed_set *const sets[3], const struct timespec *timeout, const sigset_t *mask) {
  if (nfds < 0) { errno = EINVAL; return -1; }
  struct pollfd fds[(sets[0] ? sets[0]->n : 0) + (sets[1] ? sets[1]->n : 0) + (sets[2] ? sets[2]->n : 0) + 1];
  nfds_t count = 0;
  for (int s = 0; s < 3; s++)
    for (size_t i = 0; sets[s] && i < sets[s]->n; i++)
      if (sets[s]->fds[i] < nfds) fds[count++] = (struct pollfd){ .fd = sets[s]->fds[i], .events = SET_EVENT[s] };
  int chosen = wait_sets(fds, count, timeout, mask);
  if (chosen < 0) return -1;
  for (int s = 0; s < 3; s++)
    if (sets[s]) sets[s]->n = 0;
  for (nfds_t i = 0; i < count && chosen; i++) {
    if (!(fds[i].revents & ready_for(fds[i].events))) continue;
    struct listed_set *set = sets[fds[i].events == POLLIN ? 0 : fds[i].events == POLLOUT ? 1 : 2];
    set->fds[set->n++] = fds[i].fd;
  }
  return chosen;
}

// As Linux: what is left of the timeout is written back.
static int timed_select(int nfds, void *read, void *write, void *except, struct timeval *timeout, int listed) {
  struct listed_set *lists[3] = { read, write, except };
  if (!timeout) return listed ? listed_pselect(nfds, lists, 0, 0) : pselect(nfds, read, write, except, 0, 0);
  if (timeout->tv_sec < 0 || timeout->tv_usec < 0) { errno = EINVAL; return -1; }
  struct timespec time = { .tv_sec = timeout->tv_sec + timeout->tv_usec / 1000000, .tv_nsec = timeout->tv_usec % 1000000 * 1000L };
  struct timespec end, left;
  clock_gettime(CLOCK_MONOTONIC, &end);
  end.tv_sec += time.tv_sec;
  end.tv_nsec += time.tv_nsec;
  if (end.tv_nsec >= 1000000000) { end.tv_nsec -= 1000000000; end.tv_sec++; }
  int result = listed ? listed_pselect(nfds, lists, &time, 0) : pselect(nfds, read, write, except, &time, 0);
  int error = errno;
  left_of(&end, &left);
  timeout->tv_sec = left.tv_sec;
  timeout->tv_usec = left.tv_nsec / 1000;
  errno = error;
  return result;
}

int select(int nfds, fd_set *restrict read, fd_set *restrict write, fd_set *restrict except, struct timeval *restrict timeout) {
  return timed_select(nfds, read, write, except, timeout, 0);
}

int orivon_listed_select(int, void *, void *, void *, struct timeval *) __asm__("select");
int orivon_listed_select(int nfds, void *read, void *write, void *except, struct timeval *timeout) {
  return timed_select(nfds, read, write, except, timeout, 1);
}

int orivon_listed_pselect(int, void *, void *, void *, const struct timespec *, const sigset_t *) __asm__("pselect");
int orivon_listed_pselect(int nfds, void *read, void *write, void *except, const struct timespec *timeout, const sigset_t *mask) {
  struct listed_set *lists[3] = { read, write, except };
  return listed_pselect(nfds, lists, timeout, mask);
}

typedef int epoll_waiter(int, struct epoll_event *, int, int);
struct watched { int fd; struct epoll_event *events; int most; epoll_waiter *wait; };

static int epoll_once(void *arg, const struct timespec *left) {
  struct watched *w = arg;
  long long ms = left ? (long long)left->tv_sec * 1000 + (left->tv_nsec + 999999) / 1000000 : -1;
  return w->wait(w->fd, w->events, w->most, ms > 0x7fffffff ? 0x7fffffff : (int)ms);
}

static int masked_epoll(struct watched w, const struct timespec *timeout, const sigset_t *mask) {
  return masked_wait(epoll_once, &w, timeout, mask);
}

static int masked_epoll_ms(struct watched w, int timeout, const sigset_t *mask) {
  if (!mask) return w.wait(w.fd, w.events, w.most, timeout);
  struct timespec time = { .tv_sec = timeout / 1000, .tv_nsec = timeout % 1000 * 1000000L };
  return masked_epoll(w, timeout < 0 ? 0 : &time, mask);
}

int epoll_pwait2(int fd, struct epoll_event *events, int most, const struct timespec *timeout, const sigset_t *mask) {
  return masked_epoll((struct watched){ fd, events, most, epoll_wait }, timeout, mask);
}

int epoll_pwait(int fd, struct epoll_event *events, int most, int timeout, const sigset_t *mask) {
  return masked_epoll_ms((struct watched){ fd, events, most, epoll_wait }, timeout, mask);
}
