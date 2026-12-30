// Record locks, open-file-description locks, lockf: between a program and the ones it starts.
// build: fork
// covers: o:F_GETLK o:F_SETLK o:F_SETLKW o:F_OFD_GETLK o:F_OFD_SETLK o:F_OFD_SETLKW b:17
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
#include "say.h"
static int lk(int fd, int cmd, int type, off_t start, off_t len, int whence) { struct flock l = {0}; l.l_type = type; l.l_whence = whence; l.l_start = start; l.l_len = len; return fcntl(fd, cmd, &l); }
static void get(const char *label, int fd, int cmd, int type, off_t start, off_t len, pid_t a, pid_t b) {
  struct flock l = {0}; l.l_type = type; l.l_start = start; l.l_len = len; l.l_whence = SEEK_SET;
  if (fcntl(fd, cmd, &l)) { printf("%s: -1 %s\n", label, en(errno)); return; }
  if (l.l_type == F_UNLCK) printf("%s: free (start %lld len %lld)\n", label, (long long)l.l_start, (long long)l.l_len);
  else printf("%s: %s start %lld len %lld whence %d by %s\n", label, l.l_type == F_RDLCK ? "read" : "write", (long long)l.l_start, (long long)l.l_len, l.l_whence, l.l_pid == a ? "first" : l.l_pid == b ? "second" : l.l_pid == -1 ? "-1" : "another");
  fflush(stdout);
}
// Runs a step in a child and waits for it.
#define IN_CHILD(...) do { pid_t c_ = fork(); if (!c_) { __VA_ARGS__; fflush(stdout); _exit(0); } waitpid(c_, 0, 0); } while (0)
static void nothing(int s) {}
static volatile sig_atomic_t hit; static void count(int s) { hit++; }
int main(void) {
  int fd = open("f", O_CREAT | O_RDWR | O_TRUNC, 0644); write(fd, "0123456789", 10);
  pid_t me = getpid();
  R("write lock", lk(fd, F_SETLK, F_WRLCK, 0, 4, SEEK_SET));
  R("read lock beside", lk(fd, F_SETLK, F_RDLCK, 6, 2, SEEK_SET));
  get("own lock is free to me", fd, F_GETLK, F_WRLCK, 0, 0, me, 0);
  IN_CHILD(int o = open("f", O_RDWR);
    get("child sees write", o, F_GETLK, F_RDLCK, 0, 0, me, 0);
    R("child not inherited", lk(fd, F_SETLK, F_WRLCK, 0, 1, SEEK_SET));
    R("child write over", lk(o, F_SETLK, F_WRLCK, 3, 1, SEEK_SET));
    R("child read over write", lk(o, F_SETLK, F_RDLCK, 3, 1, SEEK_SET));
    R("child read over read", lk(o, F_SETLK, F_RDLCK, 6, 2, SEEK_SET));
    get("write over read seen", o, F_GETLK, F_WRLCK, 6, 1, me, 0);
    get("read over read free", o, F_GETLK, F_RDLCK, 6, 1, me, 0);
    R("child beside", lk(o, F_SETLK, F_WRLCK, 4, 2, SEEK_SET));
    R("child to end", lk(o, F_SETLK, F_WRLCK, 100, 0, SEEK_SET));
    R("child unlock nothing held", lk(o, F_SETLK, F_UNLCK, 0, 4, SEEK_SET)));
  R("after the child is gone", lk(fd, F_SETLK, F_WRLCK, 100, 5, SEEK_SET)); lk(fd, F_SETLK, F_UNLCK, 0, 0, SEEK_SET);
  // Splitting and merging.
  lk(fd, F_SETLK, F_WRLCK, 0, 10, SEEK_SET); lk(fd, F_SETLK, F_UNLCK, 3, 4, SEEK_SET);
  IN_CHILD(get("split low", fd, F_GETLK, F_WRLCK, 0, 0, me, 0); get("split hole", fd, F_GETLK, F_WRLCK, 3, 4, me, 0); get("split high", fd, F_GETLK, F_WRLCK, 5, 0, me, 0));
  lk(fd, F_SETLK, F_WRLCK, 3, 4, SEEK_SET); IN_CHILD(get("merged", fd, F_GETLK, F_WRLCK, 8, 1, me, 0));
  lk(fd, F_SETLK, F_RDLCK, 2, 3, SEEK_SET); IN_CHILD(get("downgraded part", fd, F_GETLK, F_WRLCK, 2, 1, me, 0); get("still write before", fd, F_GETLK, F_RDLCK, 0, 1, me, 0));
  lk(fd, F_SETLK, F_UNLCK, 0, 0, SEEK_SET);
  // Whence and negative length.
  lseek(fd, 5, SEEK_SET);
  R("seek cur", lk(fd, F_SETLK, F_WRLCK, 1, 2, SEEK_CUR)); IN_CHILD(get("cur is 6", fd, F_GETLK, F_WRLCK, 0, 0, me, 0)); lk(fd, F_SETLK, F_UNLCK, 0, 0, SEEK_SET);
  R("seek end", lk(fd, F_SETLK, F_WRLCK, -3, 2, SEEK_END)); IN_CHILD(get("end is 7", fd, F_GETLK, F_WRLCK, 0, 0, me, 0)); lk(fd, F_SETLK, F_UNLCK, 0, 0, SEEK_SET);
  R("negative len", lk(fd, F_SETLK, F_WRLCK, 8, -3, SEEK_SET)); IN_CHILD(get("is 5 to 7", fd, F_GETLK, F_WRLCK, 0, 0, me, 0)); lk(fd, F_SETLK, F_UNLCK, 0, 0, SEEK_SET);
  R("before the start", lk(fd, F_SETLK, F_WRLCK, -1, 2, SEEK_SET)); R("negative past start", lk(fd, F_SETLK, F_WRLCK, 1, -2, SEEK_SET));
  R("bad whence", lk(fd, F_SETLK, F_WRLCK, 0, 1, 9)); R("bad type", lk(fd, F_SETLK, 9, 0, 1, SEEK_SET));
  R("getlk unlck", lk(fd, F_GETLK, F_UNLCK, 0, 1, SEEK_SET));
  R("closed fd", lk(99, F_SETLK, F_WRLCK, 0, 1, SEEK_SET)); R("null", fcntl(fd, F_SETLK, NULL));
  { int ro = open("f", O_RDONLY), wo = open("f", O_WRONLY); R("write lock read-only", lk(ro, F_SETLK, F_WRLCK, 0, 1, SEEK_SET)); R("read lock write-only", lk(wo, F_SETLK, F_RDLCK, 0, 1, SEEK_SET)); get("getlk on read-only asks write", ro, F_GETLK, F_WRLCK, 0, 0, me, 0); close(ro); close(wo); }
  // Close of any descriptor of the file drops the process's locks.
  lk(fd, F_SETLK, F_WRLCK, 0, 0, SEEK_SET); { int other = open("f", O_RDONLY); close(other); } IN_CHILD(get("after closing another", fd, F_GETLK, F_WRLCK, 0, 0, me, 0));
  lk(fd, F_SETLK, F_WRLCK, 0, 0, SEEK_SET); { int other = dup(fd); close(other); } IN_CHILD(get("after closing a dup", fd, F_GETLK, F_WRLCK, 0, 0, me, 0));
  { int o = open("g", O_CREAT | O_RDWR, 0644); lk(fd, F_SETLK, F_WRLCK, 0, 0, SEEK_SET); close(o); IN_CHILD(get("closing another file keeps", fd, F_GETLK, F_WRLCK, 0, 0, me, 0)); lk(fd, F_SETLK, F_UNLCK, 0, 0, SEEK_SET); }
  // F_SETLKW waits and is woken; ended by a signal.
  { int go[2], held[2]; pipe(go); pipe(held); char x;
    pid_t h = fork(); if (!h) { lk(fd, F_SETLK, F_WRLCK, 0, 0, SEEK_SET); write(held[1], "h", 1); read(go[0], &x, 1); usleep(300000); _exit(0); }
    read(held[0], &x, 1);
    R("busy", lk(fd, F_SETLK, F_WRLCK, 0, 1, SEEK_SET)); get("holder", fd, F_GETLK, F_WRLCK, 0, 1, me, h);
    struct sigaction sa = {0}; sa.sa_handler = nothing; sigaction(SIGALRM, &sa, 0); alarm(1); R("setlkw interrupted", lk(fd, F_SETLKW, F_WRLCK, 0, 1, SEEK_SET));
    sa.sa_handler = count; sa.sa_flags = SA_RESTART; sigaction(SIGUSR1, &sa, 0);
    pid_t k = fork(); if (!k) { usleep(200000); kill(me, SIGUSR1); usleep(200000); write(go[1], "g", 1); _exit(0); }
    R("setlkw restarts then gets it", lk(fd, F_SETLKW, F_WRLCK, 0, 1, SEEK_SET)); R("handler ran", hit);
    waitpid(h, 0, 0); waitpid(k, 0, 0); lk(fd, F_SETLK, F_UNLCK, 0, 0, SEEK_SET); }
  // A killed owner's locks are gone.
  { int held[2]; pipe(held); char x; pid_t h = fork(); if (!h) { lk(fd, F_SETLK, F_WRLCK, 0, 0, SEEK_SET); write(held[1], "h", 1); pause(); _exit(0); }
    read(held[0], &x, 1); R("held", lk(fd, F_SETLK, F_WRLCK, 0, 1, SEEK_SET)); kill(h, SIGKILL); R("waits out the dead", lk(fd, F_SETLKW, F_WRLCK, 0, 1, SEEK_SET)); waitpid(h, 0, 0); lk(fd, F_SETLK, F_UNLCK, 0, 0, SEEK_SET); }
  // Deadlock between two processes.
  { int held[2]; pipe(held); char x; lk(fd, F_SETLK, F_WRLCK, 0, 1, SEEK_SET);
    pid_t h = fork(); if (!h) { lk(fd, F_SETLK, F_WRLCK, 1, 1, SEEK_SET); write(held[1], "h", 1); int rc = lk(fd, F_SETLKW, F_WRLCK, 0, 1, SEEK_SET); _exit(rc ? 1 : 0); }
    read(held[0], &x, 1); usleep(300000); R("deadlock", lk(fd, F_SETLKW, F_WRLCK, 1, 1, SEEK_SET)); lk(fd, F_SETLK, F_UNLCK, 0, 1, SEEK_SET); int st; waitpid(h, &st, 0); R("other got it", WEXITSTATUS(st)); }
  lk(fd, F_SETLK, F_UNLCK, 0, 0, SEEK_SET);
  // Open file description locks.
  { struct flock l = {0}; l.l_type = F_WRLCK; l.l_pid = 5; R("ofd pid must be 0", fcntl(fd, F_OFD_SETLK, &l)); R("ofd getlk pid must be 0", fcntl(fd, F_OFD_GETLK, &l)); }
  R("ofd write", lk(fd, F_OFD_SETLK, F_WRLCK, 0, 4, SEEK_SET));
  { int o = open("f", O_RDWR); R("ofd same process other open", lk(o, F_OFD_SETLK, F_WRLCK, 0, 1, SEEK_SET)); R("record lock against ofd", lk(o, F_SETLK, F_WRLCK, 0, 1, SEEK_SET));
    get("ofd getlk", o, F_OFD_GETLK, F_WRLCK, 0, 0, me, 0); get("record getlk sees ofd", o, F_GETLK, F_WRLCK, 0, 0, me, 0);
    int d = dup(fd); R("ofd dup shares", lk(d, F_OFD_SETLK, F_WRLCK, 0, 1, SEEK_SET)); close(d); R("kept after closing a dup", lk(o, F_OFD_SETLK, F_WRLCK, 0, 1, SEEK_SET));
    IN_CHILD(R("ofd inherited", lk(fd, F_OFD_SETLK, F_WRLCK, 0, 1, SEEK_SET)); int q = open("f", O_RDWR); R("child own open refused", lk(q, F_OFD_SETLK, F_WRLCK, 0, 1, SEEK_SET)));
    R("kept after child exit", lk(o, F_OFD_SETLK, F_WRLCK, 0, 1, SEEK_SET));
    close(fd); R("freed by last close", lk(o, F_OFD_SETLK, F_WRLCK, 0, 1, SEEK_SET)); close(o); }
  fd = open("f", O_RDWR);
  // F_OFD_SETLKW: between two opens in two threads is a wait; a signal ends it.
  { int o = open("f", O_RDWR); lk(o, F_OFD_SETLK, F_WRLCK, 0, 0, SEEK_SET);
    struct sigaction sa = {0}; sa.sa_handler = nothing; sigaction(SIGALRM, &sa, 0); alarm(1); R("ofd setlkw interrupted", lk(fd, F_OFD_SETLKW, F_WRLCK, 0, 1, SEEK_SET));
    pid_t h = fork(); if (!h) { usleep(300000); lk(o, F_OFD_SETLK, F_UNLCK, 0, 0, SEEK_SET); _exit(0); }
    R("ofd setlkw woken", lk(fd, F_OFD_SETLKW, F_WRLCK, 0, 1, SEEK_SET)); waitpid(h, 0, 0); close(o); lk(fd, F_OFD_SETLK, F_UNLCK, 0, 0, SEEK_SET); }
  // lockf
  lseek(fd, 0, SEEK_SET);
  R("lockf lock", lockf(fd, F_LOCK, 5)); R("lockf test own", lockf(fd, F_TEST, 5));
  IN_CHILD(R("lockf child tlock", lockf(fd, F_TLOCK, 5)); R("lockf child test", lockf(fd, F_TEST, 5)); lseek(fd, 5, SEEK_SET); R("lockf child beyond", lockf(fd, F_TLOCK, 0)));
  lseek(fd, 0, SEEK_SET); R("lockf unlock", lockf(fd, F_ULOCK, 5)); IN_CHILD(R("lockf child after", lockf(fd, F_TLOCK, 5)));
  R("lockf bad cmd", lockf(fd, 77, 1)); R("lockf closed", lockf(99, F_LOCK, 1));
  { int ro = open("f", O_RDONLY); R("lockf read-only", lockf(ro, F_TLOCK, 1)); close(ro); }
  return 0;
}
