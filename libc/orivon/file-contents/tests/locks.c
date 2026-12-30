// fcntl's record locks, flock and lockf, among a program and those it starts.
// build: fork
// covers: f:fcntl f:flock f:lockf
#include "t.h"
#include <sys/file.h>
#include <sys/wait.h>
#include <signal.h>

static void child_says(const char *what, void (*f)(void)) {
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) { f(); fflush(stdout); _exit(0); }
  int st;
  waitpid(pid, &st, 0);
  if (!WIFEXITED(st)) printf("%s: child ended badly\n", what);
}
static struct flock lk(int type, long start, long len) { struct flock l = {0}; l.l_type = type; l.l_whence = SEEK_SET; l.l_start = start; l.l_len = len; return l; }
static void probe_range(long start, long len) {
  int fd = open("f", O_RDWR);
  struct flock l = lk(F_WRLCK, start, len);
  if (fcntl(fd, F_GETLK, &l)) { printf("getlk %s\n", en(errno)); return; }
  if (l.l_type == F_UNLCK) printf("  %ld+%ld free\n", start, len);
  else printf("  %ld+%ld held %s at %lld len %lld by parent %d\n", start, len, l.l_type == F_RDLCK ? "read" : "write", (long long)l.l_start, (long long)l.l_len, l.l_pid == getppid());
  close(fd);
}
static void look(void) { probe_range(0, 0); probe_range(5, 1); probe_range(20, 10); }
static void try_set(void) {
  int fd = open("f", O_RDWR);
  struct flock l = lk(F_WRLCK, 0, 10);
  CK("child write lock", fcntl(fd, F_SETLK, &l));
  l = lk(F_RDLCK, 0, 10);
  CK("child read lock", fcntl(fd, F_SETLK, &l));
  l = lk(F_WRLCK, 100, 5);
  CK("child other range", fcntl(fd, F_SETLK, &l));
}
static void try_flock(void) {
  int fd = open("f", O_RDWR);
  CK("child LOCK_EX|NB", flock(fd, LOCK_EX | LOCK_NB));
  CK("child LOCK_SH|NB", flock(fd, LOCK_SH | LOCK_NB));
}
static void try_lockf(void) {
  int fd = open("f", O_RDWR);
  CK("child F_TEST", lockf(fd, F_TEST, 10));
  CK("child F_TLOCK", lockf(fd, F_TLOCK, 10));
}
static void waits(void) {
  int fd = open("f", O_RDWR);
  struct flock l = lk(F_WRLCK, 0, 10);
  CK("child F_SETLKW got it", fcntl(fd, F_SETLKW, &l));
}
static void nothing(int s) {}

int main(void) {
  put("f", "0123456789012345678901234567890123456789");
  int fd = open("f", O_RDWR), ro = open("f", O_RDONLY), wo = open("f", O_WRONLY);
  struct flock l = lk(F_RDLCK, 0, 10);
  CK("read lock", fcntl(fd, F_SETLK, &l));
  child_says("look", look);
  child_says("try", try_set);
  l = lk(F_WRLCK, 5, 1);
  CK("upgrade a byte", fcntl(fd, F_SETLK, &l));
  child_says("look", look);
  l = lk(F_UNLCK, 0, 0);
  CK("unlock all", fcntl(fd, F_SETLK, &l));
  child_says("look", look);
  l = lk(F_WRLCK, 20, 0);
  CK("lock to the end", fcntl(fd, F_SETLK, &l));
  child_says("look", look);
  l = lk(F_UNLCK, 25, 2);
  CK("unlock the middle", fcntl(fd, F_SETLK, &l));
  child_says("look", look);
  l = lk(F_UNLCK, 0, 0);
  fcntl(fd, F_SETLK, &l);
  l = lk(F_RDLCK, 0, 1);
  CK("read lock on write only", fcntl(wo, F_SETLK, &l));
  l = lk(F_WRLCK, 0, 1);
  CK("write lock on read only", fcntl(ro, F_SETLK, &l));
  l = lk(F_WRLCK, -1, 1);
  CK("negative start", fcntl(fd, F_SETLK, &l));
  l = lk(F_WRLCK, 10, -5);
  CK("negative length is before start", fcntl(fd, F_SETLK, &l));
  child_says("look", look);
  l = lk(F_UNLCK, 0, 0);
  fcntl(fd, F_SETLK, &l);
  l = lk(99, 0, 1);
  CK("bad type", fcntl(fd, F_SETLK, &l));
  // Closing any descriptor of the file lets the process's locks go.
  l = lk(F_WRLCK, 0, 10);
  fcntl(fd, F_SETLK, &l);
  close(open("f", O_RDONLY));
  child_says("look after another close", look);
  // A wait ends when the holder lets go.
  l = lk(F_WRLCK, 0, 10);
  fcntl(fd, F_SETLK, &l);
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) { waits(); fflush(stdout); _exit(0); }
  usleep(200000);
  l = lk(F_UNLCK, 0, 0);
  fcntl(fd, F_SETLK, &l);
  waitpid(pid, 0, 0);
  // A signal ends a wait with EINTR.
  l = lk(F_WRLCK, 0, 10);
  fcntl(fd, F_SETLK, &l);
  fflush(stdout);
  pid = fork();
  if (pid == 0) {
    struct sigaction a = {0};
    a.sa_handler = nothing;
    sigaction(SIGALRM, &a, 0);
    alarm(1);
    int c = open("f", O_RDWR);
    struct flock k = lk(F_WRLCK, 0, 10);
    CK("child F_SETLKW with a signal", fcntl(c, F_SETLKW, &k));
    fflush(stdout);
    _exit(0);
  }
  waitpid(pid, 0, 0);
  l = lk(F_UNLCK, 0, 0);
  fcntl(fd, F_SETLK, &l);
  // Open file description locks.
  l = lk(F_WRLCK, 0, 5);
  CK("OFD lock", fcntl(fd, F_OFD_SETLK, &l));
  CK("OFD conflicts with another description", (l = lk(F_WRLCK, 0, 5), fcntl(open("f", O_RDWR), F_OFD_SETLK, &l)));
  l = lk(F_WRLCK, 0, 5);
  CK("but not with itself", fcntl(fd, F_OFD_SETLK, &l));
  l = lk(F_UNLCK, 0, 0);
  CK("OFD unlock", fcntl(fd, F_OFD_SETLK, &l));
  // flock.
  CK("LOCK_EX", flock(fd, LOCK_EX));
  child_says("flock", try_flock);
  CK("convert to shared", flock(fd, LOCK_SH));
  child_says("flock", try_flock);
  CK("another open conflicts", flock(ro, LOCK_EX | LOCK_NB));
  CK("unlock", flock(fd, LOCK_UN));
  child_says("flock", try_flock);
  CK("on read only", flock(ro, LOCK_EX));
  CK("on a dup", flock(dup(ro), LOCK_EX | LOCK_NB));
  flock(ro, LOCK_UN);
  CK("flock bad op", flock(fd, 0));
  CK("flock bad fd", flock(99, LOCK_SH));
  // lockf, from the offset on.
  lseek(fd, 0, SEEK_SET);
  CK("F_LOCK", lockf(fd, F_LOCK, 10));
  child_says("lockf", try_lockf);
  CK("F_TEST own", lockf(fd, F_TEST, 10));
  CK("F_ULOCK", lockf(fd, F_ULOCK, 10));
  child_says("lockf", try_lockf);
  CK("lockf read only", lockf(ro, F_LOCK, 1));
  CK("lockf bad command", lockf(fd, 99, 1));
  CK("lockf bad fd", lockf(99, F_LOCK, 1));
  return 0;
}
