// covers: f:eventfd f:eventfd_read f:eventfd_write
#include "common.h"
#include <sys/eventfd.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <signal.h>
#include <sys/stat.h>

static int ev(int fd) { struct pollfd p = {fd, POLLIN | POLLOUT, 0}; poll(&p, 1, 0); return p.revents; }
static int fd2, sem;
static void *slow(void *x) { usleep(1600000); eventfd_write(fd2, 5); return 0; }
static void *later(void *x) { usleep(200000); eventfd_write(fd2, (uint64_t)(long)x); return 0; }
static void *drain(void *x) { usleep(200000); eventfd_t v; eventfd_read(fd2, &v); return 0; }
static void *taker(void *x) { eventfd_t v; return (void *)(long)(eventfd_read(sem, &v) == 0 ? (long)v : -1); }
static volatile sig_atomic_t got;
static void h(int s) { got++; }
int main(void) {
  uint64_t v; eventfd_t ev_;
  int fd = eventfd(0, 0);
  printf("flags: cloexec %d nonblock %d\n", fcntl(fd, F_GETFD) & 1, !!(fcntl(fd, F_GETFL) & O_NONBLOCK));
  printf("poll at 0: 0x%x\n", ev(fd));
  R("write 3", eventfd_write(fd, 3)); R("write 4", eventfd_write(fd, 4));
  printf("poll: 0x%x\n", ev(fd));
  R("read", eventfd_read(fd, &ev_)); printf("value %llu\n", (unsigned long long)ev_);
  printf("poll after read: 0x%x\n", ev(fd));
  R("write(8)", write(fd, &(uint64_t){9}, 8));
  R("read short 4", read(fd, &v, 4));
  R("write short 4", write(fd, &v, 4));
  R("write 0", write(fd, &v, 0));
  R("read 16", read(fd, &(uint64_t[2]){0}, 16));
  R("write all ones", write(fd, &(uint64_t){UINT64_MAX}, 8));
  R("write 0 value", write(fd, &(uint64_t){0}, 8));
  eventfd_write(fd, 4);
  R("read", eventfd_read(fd, &ev_)); printf("value %llu\n", (unsigned long long)ev_);
  R("pread", pread(fd, &v, 8, 0));
  struct stat st; fstat(fd, &st); printf("stat: size %ld, a fifo %d, a sock %d, a reg %d\n", (long)st.st_size, S_ISFIFO(st.st_mode), S_ISSOCK(st.st_mode), S_ISREG(st.st_mode));
  close(fd);
  R("read closed", eventfd_read(fd, &ev_)); R("write closed", eventfd_write(fd, 1));
  R("eventfd bad flags", eventfd(0, 0x1000000));
  fd = eventfd(5, EFD_NONBLOCK | EFD_CLOEXEC);
  printf("flags: cloexec %d nonblock %d\n", fcntl(fd, F_GETFD) & 1, !!(fcntl(fd, F_GETFL) & O_NONBLOCK));
  R("read initial", eventfd_read(fd, &ev_)); printf("value %llu\n", (unsigned long long)ev_);
  R("read empty", eventfd_read(fd, &ev_));
  R("write near max", eventfd_write(fd, UINT64_MAX - 1));
  printf("poll at max: 0x%x\n", ev(fd));
  R("write over", eventfd_write(fd, 1));
  R("write 0 at max", eventfd_write(fd, 0));
  eventfd_read(fd, &ev_); printf("value %llu\n", (unsigned long long)ev_);
  close(fd);
  fd = eventfd(0xffffffffu, EFD_NONBLOCK); eventfd_read(fd, &ev_); printf("initial uint max %llu\n", (unsigned long long)ev_); close(fd);
  // semaphore
  fd = eventfd(3, EFD_SEMAPHORE | EFD_NONBLOCK);
  for (int i = 0; i < 4; i++) { errno = 0; int r = eventfd_read(fd, &ev_); printf("sem read %d: %d %llu %s\n", i, r, r ? 0ULL : (unsigned long long)ev_, en(r ? errno : 0)); }
  close(fd);
  // blocking
  fd2 = eventfd(0, 0); pthread_t t;
  pthread_create(&t, 0, later, (void *)11L); R("blocking read", eventfd_read(fd2, &ev_)); printf("value %llu\n", (unsigned long long)ev_); pthread_join(t, 0);
  eventfd_write(fd2, UINT64_MAX - 1);
  pthread_create(&t, 0, drain, 0); R("blocking write over", eventfd_write(fd2, 5)); pthread_join(t, 0);
  eventfd_read(fd2, &ev_); printf("value %llu\n", (unsigned long long)ev_);
  sem = eventfd(0, EFD_SEMAPHORE); pthread_t ts[8];
  for (int i = 0; i < 8; i++) pthread_create(&ts[i], 0, taker, 0);
  usleep(200000); eventfd_write(sem, 8);
  long sum = 0; for (int i = 0; i < 8; i++) { void *r; pthread_join(ts[i], &r); sum += (long)r; }
  printf("eight takers got %ld\n", sum);
  // a signal ends a blocking read, or restarts it
  struct sigaction sa = {.sa_handler = h}; sigaction(SIGALRM, &sa, 0);
  alarm(1); R("read with signal", eventfd_read(fd2, &ev_)); printf("handler ran %d\n", (int)got);
  sa.sa_flags = SA_RESTART; sigaction(SIGALRM, &sa, 0);
  got = 0; sigset_t s; sigemptyset(&s); sigaddset(&s, SIGALRM); pthread_sigmask(SIG_BLOCK, &s, 0);
  pthread_create(&t, 0, slow, 0); pthread_sigmask(SIG_UNBLOCK, &s, 0);
  alarm(1); R("read with SA_RESTART", eventfd_read(fd2, &ev_)); printf("value %llu ran %d\n", (unsigned long long)ev_, (int)got); pthread_join(t, 0);
  // many counts from many threads
  int acc = eventfd(0, 0); fd2 = acc;
  for (int i = 0; i < 8; i++) pthread_create(&ts[i], 0, later, (void *)1000L);
  for (int i = 0; i < 8; i++) pthread_join(ts[i], 0);
  eventfd_read(acc, &ev_); printf("sum %llu\n", (unsigned long long)ev_);
  return 0;
}
