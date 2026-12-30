// build: fork
// covers: f:vfork f:fork
// limit: 60
// What a child made by vfork() may do besides exec and _exit where the system allows it: fork, vfork, start programs and threads' work, on the memory it
// borrows; and what its parent finds afterwards.
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
static char self[4096];
static volatile int shared, seen[16];
static volatile int got_usr1, got_usr2, got_chld;

static void say (const char *what, long is) { printf("%s: %ld\n", what, is); fflush(stdout); }
static int wait_for (pid_t pid) {
  int status = -1;
  pid_t r;
  do r = waitpid(pid, &status, 0); while (r < 0 && errno == EINTR);
  if (r != pid) return -errno;
  return WIFEXITED(status) ? WEXITSTATUS(status) : 1000 + WTERMSIG(status);
}
static void on_usr1 (int s) { (void)s; got_usr1++; }
static void on_usr2 (int s) { (void)s; got_usr2++; }
static void on_chld (int s) { (void)s; got_chld++; }

static void copies (void) {
  puts("-- fork in a vfork child: a copy of its own");
  shared = 1;
  pid_t me = getpid(), pid = vfork();
  if (pid == 0) {
    shared = 2;
    pid_t child = getpid();
    seen[0] = child != me && getppid() == me;
    pid_t grand = fork();
    if (grand == 0) {
      int ok = getppid() == child && getpid() != child && shared == 2;
      shared = 99;
      _exit(ok ? 7 : 8);
    }
    seen[1] = grand > 0;
    seen[2] = wait_for(grand);
    seen[3] = shared;
    seen[4] = getpid() == child;
    shared = 3;
    _exit(5);
  }
  say("the child has its own number and this parent", seen[0]);
  say("fork answers a number", seen[1]);
  say("what the grandchild said", seen[2]);
  say("the grandchild's write stayed in its copy", seen[3]);
  say("the child is who it was", seen[4]);
  say("the child's write is the parent's", shared);
  say("the child's status", wait_for(pid));
  say("I am who I was", getpid() == me);
  say("no child is left", waitpid(-1, NULL, 0) == -1 && errno == ECHILD);
}

// What busybox's timeout does: the grandchild stays and watches, the child leaves at once, the parent becomes the program.
static void outlives (void) {
  puts("-- the grandchild goes on when the child has gone");
  int p[2];
  if (pipe(p) != 0) return;
  pid_t pid = vfork();
  if (pid == 0) {
    pid_t child = getpid(), grand = fork();
    if (grand < 0) _exit(1);
    if (grand > 0) _exit(0);
    while (getppid() == child) usleep(1000);
    char *line = malloc(100);
    int n = snprintf(line, 100, "written by one whose parent is gone");
    write(p[1], line, n);
    _exit(0);
  }
  close(p[1]);
  say("the child's status", wait_for(pid));
  char line[100];
  ssize_t n = read(p[0], line, sizeof line);
  printf("%.*s\n", (int)n, line);
  say("then the pipe ends", read(p[0], line, sizeof line));
  close(p[0]);
}

static void starts (void) {
  puts("-- the child forks, and then becomes a program");
  pid_t pid = vfork();
  if (pid == 0) {
    pid_t grand = fork();
    if (grand == 0) { execl(self, self, "exit", "4", (char *)0); _exit(99); }
    seen[0] = wait_for(grand);
    char text[12];
    snprintf(text, sizeof text, "%d", 20 + seen[0]);
    execl(self, self, "exit", text, (char *)0);
    _exit(98);
  }
  say("the grandchild's program", seen[0]);
  say("the child's program", wait_for(pid));

  pid = vfork();
  if (pid == 0) {
    pid_t grand = fork();
    if (grand == 0) _exit(3);
    execl("/there/is/no/such", "x", (char *)0);
    seen[1] = errno == ENOENT;
    seen[2] = wait_for(grand);
    _exit(6);
  }
  say("an exec that fails leaves it the child", seen[1]);
  say("which still waits for its own", seen[2]);
  say("status", wait_for(pid));
}

static int deep (int n) {
  char room[200];
  memset(room, n, sizeof room);
  if (n > 0) { int below = deep(n - 1); return below < 0 ? below : below + (room[n] == n); }
  pid_t pid = fork();
  if (pid == 0) return 1000;
  return wait_for(pid);
}

static void many (void) {
  puts("-- several, and from deep in a stack");
  pid_t pid = vfork();
  if (pid == 0) {
    int sum = 0;
    pid_t all[5];
    for (int i = 0; i < 5; i++) if ((all[i] = fork()) == 0) { usleep(1000 * (5 - i)); _exit(i + 1); }
    for (int i = 0; i < 5; i++) sum = sum * 10 + wait_for(all[i]);
    seen[0] = sum;
    int r = deep(40);
    if (r >= 1000) _exit(r - 1000);
    seen[1] = r;
    jmp_buf place;
    volatile int turns = 0;
    int at = setjmp(place);
    pid_t g = fork();
    if (g == 0) { if (turns == 1) _exit(at); _exit(50); }
    seen[2 + turns] = wait_for(g);
    if (turns++ == 0) longjmp(place, 9);
    _exit(0);
  }
  say("five grandchildren", seen[0]);
  say("a fork 40 calls down returns to each of them", seen[1]);
  say("setjmp, fork", seen[2]);
  say("longjmp, fork", seen[3]);
  say("status", wait_for(pid));
}

static void of_its_own (void) {
  puts("-- signals, folder and descriptors");
  signal(SIGUSR1, on_usr1);
  signal(SIGUSR2, SIG_DFL);
  got_usr1 = got_usr2 = got_chld = 0;
  mkdir("inside", 0755);
  int p[2];
  if (pipe(p) != 0) return;
  pid_t pid = vfork();
  if (pid == 0) {
    signal(SIGUSR1, SIG_IGN);
    signal(SIGUSR2, on_usr2);
    signal(SIGCHLD, on_chld);
    sigset_t block;
    sigemptyset(&block);
    sigaddset(&block, SIGHUP);
    sigprocmask(SIG_BLOCK, &block, NULL);
    chdir("inside");
    int extra = dup(p[1]);
    pid_t grand = fork();
    if (grand == 0) {
      int ok = 0;
      raise(SIGUSR1);
      raise(SIGUSR2);
      ok |= (got_usr1 == 0) << 0 | (got_usr2 == 1) << 1;
      sigset_t now;
      sigprocmask(SIG_BLOCK, NULL, &now);
      ok |= (sigismember(&now, SIGHUP) == 1) << 2;
      raise(SIGHUP);
      sigpending(&now);
      ok |= (sigismember(&now, SIGHUP) == 1) << 3;
      char folder[4096];
      ok |= (getcwd(folder, sizeof folder) != NULL && strcmp(strrchr(folder, '/'), "/inside") == 0) << 4;
      ok |= (write(extra, "x", 1) == 1) << 5;
      struct sigaction was;
      sigaction(SIGUSR1, NULL, &was);
      ok |= (was.sa_handler == SIG_IGN) << 6;
      _exit(ok);
    }
    seen[0] = wait_for(grand);
    seen[1] = got_usr2;
    seen[2] = got_chld;
    sigset_t now;
    sigpending(&now);
    seen[3] = sigismember(&now, SIGHUP);
    _exit(0);
  }
  say("the grandchild has all of the child's", seen[0]);
  say("its handler counted in its own memory", seen[1]);
  say("its end is told to the child", seen[2]);
  say("what waits for it does not wait for the child", seen[3]);
  say("status", wait_for(pid));
  raise(SIGUSR1);
  say("the parent's handler is the parent's", got_usr1);
  struct sigaction was;
  sigaction(SIGUSR2, NULL, &was);
  say("what the child caught the parent does not", was.sa_handler == SIG_DFL);
  sigaction(SIGCHLD, NULL, &was);
  say("nor this", was.sa_handler == SIG_DFL);
  sigset_t now;
  sigprocmask(SIG_BLOCK, NULL, &now);
  say("what the child blocked the parent does not", sigismember(&now, SIGHUP));
  char folder[4096];
  say("the folder is the parent's", getcwd(folder, sizeof folder) != NULL && strcmp(strrchr(folder, '/'), "/inside") != 0);
  char c;
  close(p[1]);
  say("one byte came", read(p[0], &c, 1));
  say("and then the end", read(p[0], &c, 1));
  close(p[0]);
  signal(SIGUSR1, SIG_DFL);
  rmdir("inside");
}

static void nested (void) {
  puts("-- vfork in a vfork child");
  shared = 0;
  pid_t me = getpid(), pid = vfork();
  if (pid == 0) {
    pid_t child = getpid();
    signal(SIGUSR2, on_usr2);
    pid_t grand = vfork();
    if (grand == 0) {
      seen[0] = getppid() == child && getpid() != child;
      signal(SIGUSR2, SIG_IGN);
      shared = 41;
      pid_t great = vfork();
      if (great == 0) { shared++; _exit(1); }
      seen[1] = wait_for(great);
      seen[2] = getpid() != child && getppid() == child;
      _exit(3);
    }
    seen[3] = shared;
    seen[4] = wait_for(grand);
    seen[5] = getpid() == child && getppid() == me;
    struct sigaction was;
    sigaction(SIGUSR2, NULL, &was);
    seen[6] = was.sa_handler == on_usr2;
    grand = vfork();
    if (grand == 0) { execl(self, self, "exit", "12", (char *)0); _exit(97); }
    seen[7] = wait_for(grand);
    grand = fork();
    if (grand == 0) {
      pid_t last = vfork();
      if (last == 0) _exit(14);
      _exit(wait_for(last) + 1);
    }
    seen[8] = wait_for(grand);
    execl(self, self, "exit", "13", (char *)0);
    _exit(96);
  }
  say("the grandchild's place", seen[0]);
  say("its own child", seen[1]);
  say("it is itself after that", seen[2]);
  say("all three write one memory", seen[3]);
  say("the grandchild's status", seen[4]);
  say("the child is itself after that", seen[5]);
  say("and keeps its handler", seen[6]);
  say("a grandchild that execs", seen[7]);
  say("a fork, and a vfork in that", seen[8]);
  say("the child execs", wait_for(pid));
  say("the parent is itself", getpid() == me);
  struct sigaction was;
  sigaction(SIGUSR2, NULL, &was);
  say("with its own actions", was.sa_handler == SIG_DFL);
}

static void programs (void) {
  puts("-- posix_spawn, system and popen in a vfork child");
  setenv("SELF", self, 1);
  pid_t pid = vfork();
  if (pid == 0) {
    char *args[] = { self, "exit", "31", NULL };
    pid_t made;
    seen[0] = posix_spawn(&made, self, NULL, NULL, args, environ);
    seen[1] = seen[0] == 0 ? wait_for(made) : -1;
    int status = system("exit 32");
    seen[2] = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    char line[32] = "";
    FILE *f = popen("echo from a shell", "r");
    if (f != NULL) { fgets(line, sizeof line, f); pclose(f); }
    seen[3] = strcmp(line, "from a shell\n") == 0;
    _exit(0);
  }
  say("posix_spawn", seen[0]);
  say("its status", seen[1]);
  say("system", seen[2]);
  say("popen", seen[3]);
  say("status", wait_for(pid));
}

static volatile int stop;
static void *turns (void *arg) { volatile long *n = arg; while (!stop) { free(malloc(100)); ++*n; usleep(100); } return NULL; }
static void *one_more (void *arg) { return (char *)arg + 1; }
static void *from_a_thread (void *arg) {
  (void)arg;
  pid_t pid = vfork();
  if (pid == 0) {
    for (int i = 0; i < 10; i++) {
      pid_t grand = fork();
      if (grand == 0) {
        // The copy holds this thread alone, and it can make others.
        pthread_t t;
        void *r = NULL;
        char *room = malloc(5000);
        if (room == NULL || pthread_create(&t, NULL, one_more, (void *)10) != 0) _exit(1);
        pthread_join(t, &r);
        _exit((int)(long)r);
      }
      seen[i] = wait_for(grand);
    }
    _exit(2);
  }
  return (void *)(long)wait_for(pid);
}

static void threads (void) {
  puts("-- from a thread, beside another that allocates");
  volatile long n = 0;
  pthread_t busy, t;
  stop = 0;
  pthread_create(&busy, NULL, turns, (void *)&n);
  pthread_create(&t, NULL, from_a_thread, NULL);
  void *r = NULL;
  pthread_join(t, &r);
  int all = 0;
  for (int i = 0; i < 10; i++) all += seen[i] == 11;
  say("grandchildren that ran a thread", all);
  say("status", (long)r);
  long before = n;
  while (n < before + 5) usleep(100);
  stop = 1;
  pthread_join(busy, NULL);
  puts("the other thread went on");
}

static void out_of_a_handler (int s) {
  (void)s;
  int was = errno;
  pid_t pid = vfork();
  if (pid == 0) {
    pid_t grand = fork();
    if (grand == 0) _exit(21);
    seen[0] = wait_for(grand);
    _exit(22);
  }
  seen[1] = wait_for(pid);
  errno = was;
}

int main (int argc, char **argv) {
  if (argc == 3 && strcmp(argv[1], "exit") == 0) return atoi(argv[2]);
  ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
  if (n < 0) { perror("readlink"); return 1; }
  copies();
  outlives();
  starts();
  many();
  of_its_own();
  nested();
  programs();
  threads();
  puts("-- in a signal handler");
  signal(SIGUSR1, out_of_a_handler);
  raise(SIGUSR1);
  say("the grandchild", seen[0]);
  say("the child", seen[1]);
  puts("end");
  return 0;
}
