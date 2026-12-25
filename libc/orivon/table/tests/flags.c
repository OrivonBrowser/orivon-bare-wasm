// The fcntl, clock, signal flag and socket family constants no other area's test uses.
// build: fork
#define _GNU_SOURCE
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "say.h"

static volatile sig_atomic_t calls;
static void take(int n) { (void)n; calls++; }

int main(void) {
  char file[] = "/tmp/table-flags-XXXXXX";
  int fd = mkstemp(file);
  struct flock lock = { .l_type = F_WRLCK, .l_start = 0, .l_len = 10 };
  SAY("F_SETLK", fcntl(fd, F_SETLK, &lock));
  SAY("F_SETLKW", fcntl(fd, F_SETLKW, &lock));
  fflush(stdout);
  if (fork() == 0) {
    int other = open(file, O_RDWR);
    SAY("F_SETLK of bytes another holds", fcntl(other, F_SETLK, &lock));
    fcntl(other, F_GETLK, &lock);
    printf("F_GETLK reports the holder %d\n", lock.l_type == F_WRLCK && lock.l_pid == getppid());
    struct flock open_lock = { .l_type = F_RDLCK, .l_start = 100, .l_len = 1 };
    SAY("F_OFD_SETLKW", fcntl(other, F_OFD_SETLKW, &open_lock));
    open_lock.l_type = F_WRLCK;
    open_lock.l_pid = 0;
    int second = open(file, O_RDWR);
    SAY("F_OFD_SETLK of bytes another description reads", fcntl(second, F_OFD_SETLK, &open_lock));
    SAY("F_OFD_GETLK", fcntl(second, F_OFD_GETLK, &open_lock));
    printf("it is a read lock %d\n", open_lock.l_type == F_RDLCK);
    fflush(stdout);
    _exit(0);
  }
  wait(0);
  unlink(file);
  struct timespec t;
  SAY("CLOCK_REALTIME_ALARM", clock_gettime(CLOCK_REALTIME_ALARM, &t));
  SAY("CLOCK_BOOTTIME_ALARM", clock_gettime(CLOCK_BOOTTIME_ALARM, &t));
  SAY("CLOCK_REALTIME_ALARM resolution", clock_getres(CLOCK_REALTIME_ALARM, &t));
  struct sigaction once = { .sa_flags = SA_ONESHOT | SA_NOMASK };
  once.sa_handler = take;
  sigaction(SIGUSR1, &once, 0);
  raise(SIGUSR1);
  struct sigaction after;
  sigaction(SIGUSR1, 0, &after);
  printf("SA_ONESHOT ran once and reset %d\n", calls == 1 && after.sa_handler == SIG_DFL);
  int pair[2];
  SAY("SOCK_SEQPACKET pair", socketpair(AF_UNIX, SOCK_SEQPACKET, 0, pair));
  char bytes[8];
  write(pair[0], "ab", 2);
  write(pair[0], "cd", 2);
  printf("SOCK_SEQPACKET keeps messages apart %d\n", read(pair[1], bytes, sizeof bytes) == 2);
  return 0;
}
