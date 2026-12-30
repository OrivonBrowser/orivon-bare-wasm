// A handler without SA_RESTART that waits itself: its own signal, blocked meanwhile, ends none of its waits, and the call it interrupted still says EINTR, signal(7).
// build: fork
// limit: 60
// covers: f:sigaction f:waitpid f:waitid f:wait f:wait4 f:flock f:fcntl f:recv f:read f:accept f:sem_wait f:nanosleep f:poll
#include "t.h"
#include <fcntl.h>
#include <poll.h>
#include <semaphore.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/un.h>
static pid_t me; static int p[2], in[2], sv[2], lsn, held, mine, kind; static sem_t *sem; static volatile int ran, bad; static int err;
static void nap(int us) { struct timespec t = {0, us * 1000L}; nanosleep(&t, 0); }
static struct flock lock(int t) { struct flock l = {.l_type = t, .l_whence = SEEK_SET}; return l; }
static const char *names[] = {"waitpid", "waitid", "wait4", "wait", "read", "recv", "accept", "flock", "F_OFD_SETLKW", "sem_wait", "nanosleep", "poll"};
static void h(int s) {
  int e = errno, st = 0; char c; siginfo_t si; struct rusage ru; struct sockaddr_un a = {AF_UNIX, "hl"}; struct flock l = lock(F_WRLCK), u = lock(F_UNLCK); struct timespec t = {0, 30000000}; struct pollfd f = {in[0], POLLIN, 0};
  if (ran++ % 2) { errno = e; return; }
  if (kind == 7) flock(held, LOCK_EX);
  if (kind == 8) fcntl(held, F_OFD_SETLK, &l);
  pid_t k = fork();
  if (k == 0) {
    nap(5000); kill(me, SIGUSR1); nap(10000);
    if (kind == 4 || kind == 11) write(in[1], "a", 1);
    if (kind == 5) write(sv[1], "a", 1);
    if (kind == 6) connect(socket(AF_UNIX, SOCK_STREAM, 0), (void *)&a, sizeof a);
    if (kind == 7) flock(held, LOCK_UN);
    if (kind == 8) fcntl(held, F_OFD_SETLK, &u);
    if (kind == 9) sem_post(sem);
    _exit(3);
  }
  int ok = 0; errno = 0;
  switch (kind) {
    case 0: ok = waitpid(k, &st, 0) == k; break;
    case 1: ok = waitid(P_PID, k, &si, WEXITED | WNOWAIT) == 0; break;
    case 2: ok = wait4(k, &st, 0, &ru) == k; break;
    case 3: ok = wait(&st) > 0; break;
    case 4: ok = read(in[0], &c, 1) == 1; break;
    case 5: ok = recv(sv[0], &c, 1, 0) == 1; break;
    case 6: { int n = accept(lsn, 0, 0); ok = n >= 0; close(n); } break;
    case 7: ok = flock(mine, LOCK_EX) == 0; flock(mine, LOCK_UN); break;
    case 8: ok = fcntl(mine, F_OFD_SETLKW, &l) == 0; fcntl(mine, F_OFD_SETLK, &u); break;
    case 9: ok = sem_wait(sem) == 0; break;
    case 10: ok = nanosleep(&t, 0) == 0; break;
    case 11: ok = poll(&f, 1, 5000) == 1; read(in[0], &c, 1); break;
  }
  if (!ok) { bad++; err = errno; }
  if (kind != 0 && kind != 2 && kind != 3) while (waitpid(k, &st, 0) < 0 && errno == EINTR) bad++;
  errno = e;
}
int main(void) {
  me = getpid(); pipe(p); pipe(in); socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
  struct sockaddr_un a = {AF_UNIX, "hl"}; unlink("hl"); lsn = socket(AF_UNIX, SOCK_STREAM, 0); bind(lsn, (void *)&a, sizeof a); listen(lsn, 9);
  held = open("hlock", O_RDWR | O_CREAT, 0600); mine = open("hlock", O_RDWR);
  sem = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); sem_init(sem, 1, 0);
  on(SIGUSR1, h, 0);
  for (kind = 0; kind < 12; kind++) {
    int eintr = 0; bad = ran = err = 0;
    for (int r = 0; r < 10; r++) {
      pid_t k = 0; char c; int before = ran;
      /* half of them from raise(), the others over a read, which must say EINTR */
      if (r % 2 == 0) raise(SIGUSR1);
      else {
        if ((k = fork()) == 0) { nap(5000); kill(me, SIGUSR1); _exit(0); }
        errno = 0; if (read(p[0], &c, 1) < 0 && errno == EINTR) eintr++;
      }
      while (ran < before + 2) nap(1000);
      if (k) while (waitpid(k, 0, 0) < 0 && errno == EINTR) ;
    }
    SAY("%s: ran %d ended early %d errno %d, the read said EINTR %d", names[kind], (int)ran, (int)bad, err, eintr);
  }
  return 0;
}
