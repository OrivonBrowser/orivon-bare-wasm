// build: fork
// limit: 120
// A handler that forks, in a program with threads that maps a file: the signal arrives while the mapping reads the file,
// and the handler's fork takes the lock of the mappings, so the handler runs once the mapping is made.
// covers: f:ftruncate f:setitimer f:waitpid
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

#define FORKS 100
#define BYTES (4 << 20)


static volatile sig_atomic_t forks, failed;
static _Atomic int stop;

static void forking(int s) {
  int saved = errno, status;
  pid_t pid = fork();
  if (pid == 0) _exit(0);
  if (pid < 0 || waitpid(pid, &status, 0) != pid || status) failed = 1;
  forks++;
  errno = saved;
}

static void *beside(void *arg) {
  sigset_t set;
  sigemptyset(&set);
  sigaddset(&set, SIGALRM);
  pthread_sigmask(SIG_BLOCK, &set, 0);
  while (!stop) usleep(1000);
  return arg;
}

int main(void) {
  char name[] = "/tmp/mapped-XXXXXX";
  int fd = mkstemp(name);
  unlink(name);
  if (fd < 0 || ftruncate(fd, BYTES)) { printf("no file\n"); return 1; }
  pthread_t t;
  pthread_create(&t, 0, beside, 0);
  struct sigaction sa = {.sa_handler = forking, .sa_flags = SA_RESTART};
  sigaction(SIGALRM, &sa, 0);
  struct itimerval once = {{0, 0}, {0, 700}};
  int seen = -1, bad = 0;
  while (forks < FORKS && !failed) {
    // Armed again only once the handler has run, so the program goes on between two of them.
    if (seen != forks) { seen = forks; setitimer(ITIMER_REAL, &once, 0); }
    char *p = mmap(0, BYTES, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);
    if (p == MAP_FAILED) { bad = 1; break; }
    p[0] = 1;
    munmap(p, BYTES);
  }
  stop = 1;
  pthread_join(t, 0);
  printf("%s\n", bad ? "no mapping" : failed ? "a fork failed" : "forked from a handler beside mappings");
  return 0;
}
