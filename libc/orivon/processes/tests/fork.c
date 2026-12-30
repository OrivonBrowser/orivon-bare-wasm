// fork and vfork: from deep calls and from threads, what the child shares and what it copies, many and deep.
// build: fork
// limit: 120
// covers: f:fork f:vfork f:getpid f:getppid f:gettid
#include "common.h"
#include <pthread.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/syscall.h>

static int deep(int n, int *mark) {
  volatile char frame[200];
  frame[0] = (char)n;
  if (n == 0) {
    pid_t p = fork();
    if (p == 0) { *mark = 1; return 1; }
    await("deep fork child", p);
    return 0;
  }
  int r = deep(n - 1, mark);
  if (frame[0] != (char)n) printf("frame lost at %d\n", n);
  return r + (r ? (frame[0] == (char)n) : 0);
}
static pthread_key_t key;
static __thread int tls = 5;
static pthread_mutex_t held = PTHREAD_MUTEX_INITIALIZER;
static volatile int spin;
static void *spinner(void *a) { (void)a; while (spin) { usleep(1000); } return 0; }
static void *forker(void *a) {
  tls = 42;
  pthread_setspecific(key, a);
  pid_t before = getpid(), t = gettid();
  printf("thread: tid differs from pid %d\n", t != before);
  fflush(stdout);
  pid_t p = fork();
  if (p == 0) {
    printf("child of a thread: tls %d specific %d new-pid %d tid-is-pid %d ppid %d\n", tls, pthread_getspecific(key) == a, getpid() != before, gettid() == getpid(), getppid() == before);
    fflush(stdout);
    _exit(31);
  }
  await("thread's child", p);
  return 0;
}
static int order;
static void pre1(void) { order = order * 10 + 1; }
static void pre2(void) { order = order * 10 + 2; }
static void par(void) { order = order * 10 + 3; }
static void chi(void) { order = order * 10 + 4; }
static int global = 7;

int main(int argc, char **argv) {
  if (argc > 1) return 0;
  pid_t me = getpid();
  SAY("pid is stable", getpid() == me);
  SAY("main tid is pid", gettid() == me);
  SAY("has a parent", getppid() > 0);

  int local = 3, *heap = malloc(100 * sizeof *heap);
  heap[99] = 9;
  pid_t p = fork();
  if (p == 0) {
    printf("child: new pid %d ppid ok %d values %d %d %d\n", getpid() != me, getppid() == me, global, local, heap[99]);
    global = 1; local = 1; heap[99] = 1;
    fflush(stdout);
    _exit(0);
  }
  await("child", p);
  SAY("fork gives the child", p > 0 && p != me);
  printf("parent keeps %d %d %d\n", global, local, heap[99]);

  { int mark = 0, r = deep(150, &mark);
    if (mark) { printf("deep child returned through %d frames\n", r - 1); fflush(stdout); _exit(0); }
    printf("deep parent mark %d\n", mark); }

  // Buffered output is copied.
  printf("once or twice? ");
  p = fork();
  if (p == 0) { fflush(stdout); _exit(0); }
  await("\nbuffer child", p);

  // Open files share their place.
  { int fd = open("f", O_RDWR | O_CREAT | O_TRUNC, 0600);
    if (write(fd, "0123456789", 10) != 10) return 1;
    lseek(fd, 2, SEEK_SET);
    p = fork();
    if (p == 0) { char b[3] = {0}; if (read(fd, b, 2) != 2) _exit(1); printf("child reads %s\n", b); fflush(stdout); close(fd); _exit(0); }
    await("reader", p);
    char b[3] = {0};
    SAY("parent reads on", read(fd, b, 2));
    printf("got %s, at %ld\n", b, (long)lseek(fd, 0, SEEK_CUR));
    p = fork();
    if (p == 0) { fcntl(fd, F_SETFL, O_APPEND); fcntl(fd, F_SETFD, FD_CLOEXEC); _exit(0); }
    await("flags child", p);
    printf("status flag is shared %d, descriptor flag is not %d\n", !!(fcntl(fd, F_GETFL) & O_APPEND), fcntl(fd, F_GETFD));
    close(fd); }

  // Mappings.
  { char *priv = mmap(0, 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    char *shared = mmap(0, 65536, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (priv == MAP_FAILED || shared == MAP_FAILED) printf("mmap failed %s\n", en(errno));
    else {
      strcpy(priv, "before"); strcpy(shared, "before");
      p = fork();
      if (p == 0) { printf("child sees %s %s\n", priv, shared); strcpy(priv, "child"); strcpy(shared, "child"); fflush(stdout); _exit(0); }
      await("mapper", p);
      printf("private %s, shared %s\n", priv, shared);
    } }

  // Pipes and sockets go across.
  { int a[2], s[2]; if (pipe(a) || socketpair(AF_UNIX, SOCK_STREAM, 0, s)) return 1;
    p = fork();
    if (p == 0) { close(a[0]); close(s[0]); char b[5] = {0}; if (read(s[1], b, 4) != 4) _exit(1); if (write(a[1], b, 4) != 4) _exit(2); _exit(0); }
    close(a[1]); close(s[1]);
    SAY("send", write(s[0], "ping", 4));
    char b[5] = {0};
    SAY("back", read(a[0], b, 4));
    printf("%s\n", b);
    await("echo", p);
    SAY("end of file", read(a[0], b, 4));
    close(a[0]); close(s[0]); }

  // Signals.
  { signal(SIGUSR1, SIG_IGN); sigset_t set; sigemptyset(&set); sigaddset(&set, SIGUSR2); sigprocmask(SIG_BLOCK, &set, 0); raise(SIGUSR2);
    alarm(100);
    p = fork();
    if (p == 0) { sigset_t s; sigpending(&s); struct sigaction a; sigaction(SIGUSR1, 0, &a); sigprocmask(SIG_BLOCK, 0, &set);
      printf("child: ignored %d blocked %d pending %d alarm-left %d\n", a.sa_handler == SIG_IGN, sigismember(&set, SIGUSR2), sigismember(&s, SIGUSR2), (int)alarm(0)); fflush(stdout); _exit(0); }
    await("signal child", p);
    printf("parent's alarm runs on %d\n", alarm(0) > 0);
    signal(SIGUSR2, SIG_IGN); sigprocmask(SIG_UNBLOCK, &set, 0); }

  // atfork handlers, in their order.
  pthread_atfork(pre1, par, chi);
  pthread_atfork(pre2, 0, 0);
  order = 0;
  p = fork();
  if (p == 0) { printf("child order %d\n", order); fflush(stdout); _exit(0); }
  await("atfork", p);
  printf("parent order %d\n", order);

  // From a thread, with another one running.
  pthread_key_create(&key, 0);
  spin = 1;
  pthread_t s, f;
  pthread_create(&s, 0, spinner, 0);
  pthread_mutex_lock(&held);
  pthread_create(&f, 0, forker, &global);
  pthread_join(f, 0);
  pthread_mutex_unlock(&held);
  spin = 0;
  pthread_join(s, 0);

  // Threads work in the child.
  p = fork();
  if (p == 0) { pthread_t t[4]; spin = 0; int ok = 0; for (int i = 0; i < 4; i++) ok += !pthread_create(&t[i], 0, spinner, 0); for (int i = 0; i < 4; i++) pthread_join(t[i], 0); printf("child made %d threads\n", ok); fflush(stdout); _exit(0); }
  await("threaded child", p);

  // vfork: the parent waits for _exit or exec.
  { volatile int shared = 0;
    p = vfork();
    if (p == 0) { shared = 1; _exit(4); }
    printf("after vfork the parent sees the child's write %d\n", shared);
    await("vfork", p);
    if (copyself("prog", 0755)) return 1;
    p = vfork();
    if (p == 0) { execl("./prog", "prog", "quit", (char *)0); _exit(5); }
    SAY("vfork exec child", p > 0);
    await("vfork exec", p);
    p = vfork();
    if (p == 0) { execl("./nothere", "x", (char *)0); shared = errno; _exit(6); }
    printf("failed exec in a vfork child left %s\n", en(shared));
    await("vfork failed exec", p); }

  // Sixty at once.
  { int gate[2]; pid_t ps[60]; int made = 0, ok = 0; if (pipe(gate)) return 1;
    fflush(stdout);
    for (int i = 0; i < 60; i++) { p = fork(); if (p == 0) { close(gate[1]); char b; if (read(gate[0], &b, 1) != 0) _exit(1); _exit(i); } if (p < 0) { printf("wide fork %d: %s\n", i, en(errno)); break; } ps[made++] = p; }
    close(gate[0]); close(gate[1]);
    for (int i = 0; i < made; i++) { int st; if (waitpid(ps[i], &st, 0) == ps[i] && WIFEXITED(st) && WEXITSTATUS(st) == i) ok++; }
    printf("wide: made %d ok %d\n", made, ok); }

  // Sixty-three deep: each level waits for the next.
  { int level = 0, st = 0;
    fflush(stdout);
    while (level < 63) {
      p = fork();
      if (p == 0) { level++; continue; }
      if (p < 0) { printf("deep fork at %d: %s\n", level, en(errno)); fflush(stdout); _exit(level); }
      if (waitpid(p, &st, 0) != p) _exit(200);
      if (level) _exit(WIFEXITED(st) ? WEXITSTATUS(st) : 201);
      break;
    }
    if (level == 63) _exit(63);
    printf("deepest level reported %d\n", WEXITSTATUS(st)); }

  // One after another.
  { int ok = 0, st; fflush(stdout); for (int i = 0; i < 1000; i++) { p = fork(); if (p == 0) _exit(i & 63); if (p < 0 || waitpid(p, &st, 0) != p) break; if (WEXITSTATUS(st) == (i & 63)) ok++; } printf("in a row %d\n", ok); }
  return 0;
}
