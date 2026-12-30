// build: fork
// covers: f:shm_open f:shm_unlink b:43
// POSIX shared memory and named semaphores: shm_open, shm_unlink, sem_open, with fork and unlink while mapped.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")
static const char *en(int e) { return e == 0 ? "0" : e == EINVAL ? "EINVAL" : e == ENOENT ? "ENOENT" : e == EEXIST ? "EEXIST" : e == ENAMETOOLONG ? "ENAMETOOLONG" : e == ETIMEDOUT ? "ETIMEDOUT" : e == EAGAIN ? "EAGAIN" : e == EINTR ? "EINTR" : e == EOVERFLOW ? "EOVERFLOW" : e == EACCES ? "EACCES" : "other"; }
#define TRY(name, bad, x) do { errno = 0; int r_ = (x) == (bad); printf("%s: %s\n", name, r_ ? en(errno) : "ok"); } while (0)
static int status(pid_t p) { int s = -1; waitpid(p, &s, 0); return WIFEXITED(s) ? WEXITSTATUS(s) : 100 + WTERMSIG(s); }
static void onalrm(int s) { (void)s; }

int main(void) {
  char shm[64], sem[64], longn[400];
  snprintf(shm, sizeof shm, "/rowmem-shm-%d", (int)getpid());
  snprintf(sem, sizeof sem, "/rowmem-sem-%d", (int)getpid());
  memset(longn, 'x', sizeof longn - 1); longn[0] = '/'; longn[sizeof longn - 1] = 0;
  shm_unlink(shm); sem_unlink(sem);
  TRY("open missing", -1, shm_open(shm, O_RDWR, 0));
  int fd = shm_open(shm, O_RDWR | O_CREAT | O_EXCL, 0600);
  OK("create", fd >= 0);
  struct stat st; fstat(fd, &st);
  OK("new is empty, regular, 0600", st.st_size == 0 && S_ISREG(st.st_mode) && (st.st_mode & 0777) == 0600);
  OK("cloexec set", fcntl(fd, F_GETFD) & FD_CLOEXEC);
  TRY("create excl again", -1, shm_open(shm, O_RDWR | O_CREAT | O_EXCL, 0600));
  TRY("long name", -1, shm_open(longn, O_RDWR | O_CREAT, 0600));
  TRY("unlink missing", -1, shm_unlink("/rowmem-nothing"));
  OK("truncate", ftruncate(fd, 100000) == 0);
  char *m = mmap(NULL, 100000, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  OK("map", m != MAP_FAILED && !m[99999]);
  fflush(stdout);
  pid_t p = fork();
  if (!p) {
    int f = shm_open(shm, O_RDWR, 0);
    char *c = mmap(NULL, 100000, PROT_READ | PROT_WRITE, MAP_SHARED, f, 0);
    if (c == MAP_FAILED) _exit(1);
    strcpy(c + 5000, "by the child"); _exit(0);
  }
  OK("child by name", status(p) == 0 && !strcmp(m + 5000, "by the child"));
  close(fd);
  OK("mapping outlives close", !strcmp(m + 5000, "by the child"));
  OK("unlink", shm_unlink(shm) == 0);
  TRY("open after unlink", -1, shm_open(shm, O_RDWR, 0));
  OK("mapping outlives unlink", !strcmp(m + 5000, "by the child"));
  fd = shm_open(shm, O_RDWR | O_CREAT | O_EXCL, 0600); fstat(fd, &st);
  OK("new object after unlink is empty", st.st_size == 0 && !strcmp(m + 5000, "by the child"));
  int ro = shm_open(shm, O_RDONLY, 0);
  OK("read only open", ro >= 0);
  TRY("shared write of read only", MAP_FAILED, mmap(NULL, 10, PROT_WRITE, MAP_SHARED, ro, 0));
  ftruncate(fd, 10); int again = shm_open(shm, O_RDWR | O_TRUNC, 0); fstat(again, &st);
  OK("O_TRUNC empties", st.st_size == 0);
  close(again); close(ro); close(fd); shm_unlink(shm); munmap(m, 100000);

  TRY("sem open missing", SEM_FAILED, sem_open(sem, 0));
  sem_t *s = sem_open(sem, O_CREAT | O_EXCL, 0600, 2);
  OK("sem create", s != SEM_FAILED);
  int v = -1; sem_getvalue(s, &v); OK("initial value", v == 2);
  TRY("sem excl again", SEM_FAILED, sem_open(sem, O_CREAT | O_EXCL, 0600, 1));
  TRY("sem value too big", SEM_FAILED, sem_open("/rowmem-toobig", O_CREAT, 0600, 0x80000000u));
  TRY("sem long name", SEM_FAILED, sem_open(longn, O_CREAT, 0600, 1));
  sem_t *s2 = sem_open(sem, 0);
  OK("second open same address", s2 == s);
  OK("wait twice", !sem_wait(s) && !sem_trywait(s2));
  TRY("trywait empty", -1, sem_trywait(s));
  struct timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_nsec += 30000000; if (t.tv_nsec >= 1000000000) t.tv_sec++, t.tv_nsec -= 1000000000;
  TRY("timedwait expires", -1, sem_timedwait(s, &t));
  struct timespec past = {0, 0};
  TRY("timedwait past", -1, sem_timedwait(s, &past));
  struct timespec badns = {0, 2000000000};
  TRY("timedwait bad nsec", -1, sem_timedwait(s, &badns));
  struct sigaction sa = {0}; sa.sa_handler = onalrm; sigaction(SIGALRM, &sa, NULL);
  alarm(1);
  TRY("wait interrupted", -1, sem_wait(s));
  fflush(stdout); p = fork();
  if (!p) { sem_t *c = sem_open(sem, 0); if (c == SEM_FAILED) _exit(1); usleep(100000); sem_post(c); _exit(0); }
  OK("post from child wakes", !sem_wait(s)); OK("child status", status(p) == 0);
  OK("close", !sem_close(s2));
  OK("still usable after one close", !sem_post(s) && !sem_wait(s));
  fflush(stdout); p = fork();
  if (!p) { usleep(150000); sem_post(s); _exit(0); }
  OK("sem unlink", !sem_unlink(sem));
  OK("waits work after unlink", !sem_wait(s)); status(p);
  TRY("unlink again", -1, sem_unlink(sem));
  sem_t *n = sem_open(sem, O_CREAT, 0600, 5); sem_getvalue(n, &v);
  OK("new after unlink is new", n != SEM_FAILED && v == 5);
  sem_close(n); sem_close(s); sem_unlink(sem);

  sem_t u; OK("init", !sem_init(&u, 0, 0));
  TRY("init too big", -1, sem_init(&u, 0, 0x80000000u));
  sem_init(&u, 0, 2147483647u);
  TRY("post overflow", -1, sem_post(&u));
  OK("destroy", !sem_destroy(&u));
  return 0;
}
