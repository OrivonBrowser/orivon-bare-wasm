// build: eh
// covers: f:vfork
// A vfork child that calls vfork itself, some levels down: each parent goes on where it was, with its own number, signal actions, mask and folder, when
// its child has become a program or left.
#include <errno.h>
#include <pthread.h>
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
static volatile int seen[16], shared;

static void say (const char *what, long is) { printf("%s: %ld\n", what, is); fflush(stdout); }
static int wait_for (pid_t pid) {
  int status = -1;
  pid_t r;
  do r = waitpid(pid, &status, 0); while (r < 0 && errno == EINTR);
  if (r != pid) return -errno;
  return WIFEXITED(status) ? WEXITSTATUS(status) : 1000 + WTERMSIG(status);
}
static void one (int s) { (void)s; seen[14]++; }
static void two (int s) { (void)s; seen[15]++; }
static int caught (int s) {
  struct sigaction was;
  sigaction(s, NULL, &was);
  return was.sa_handler == one ? 1 : was.sa_handler == two ? 2 : was.sa_handler == SIG_IGN ? 3 : 0;
}
static int in_folder (const char *name) {
  char path[4096];
  return getcwd(path, sizeof path) != NULL && strcmp(strrchr(path, '/') + 1, name) == 0;
}

static int chain (int depth) {
  pid_t me = getpid(), pid = vfork();
  if (pid < 0) return -errno;
  if (pid == 0) {
    if (getppid() != me) _exit(100);
    shared++;
    if (depth > 1) _exit(chain(depth - 1) + 1);
    execl(self, self, "exit", "1", (char *)0);
    _exit(101);
  }
  int r = wait_for(pid);
  return getpid() == me ? r : 102;
}

static void *of_a_thread (void *arg) { (void)arg; return (void *)(long)chain(3); }

int main (int argc, char **argv) {
  if (argc == 3) return atoi(argv[2]);
  ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
  if (n < 0) { perror("readlink"); return 1; }

  for (int depth = 1; depth <= 6; depth++) { shared = 0; int r = chain(depth); printf("%d deep: %d, %d ran\n", depth, r, shared); }

  mkdir("a", 0755);
  mkdir("a/b", 0755);
  signal(SIGUSR1, one);
  pid_t pid = vfork();
  if (pid == 0) {
    signal(SIGUSR1, two);
    sigset_t s;
    sigemptyset(&s);
    sigaddset(&s, SIGHUP);
    sigprocmask(SIG_BLOCK, &s, NULL);
    chdir("a");
    pid_t grand = vfork();
    if (grand == 0) {
      seen[0] = caught(SIGUSR1);
      signal(SIGUSR1, SIG_IGN);
      sigprocmask(SIG_BLOCK, NULL, &s);
      seen[1] = sigismember(&s, SIGHUP);
      sigaddset(&s, SIGINT);
      sigprocmask(SIG_BLOCK, &s, NULL);
      raise(SIGHUP);
      chdir("b");
      seen[2] = in_folder("b");
      _exit(3);
    }
    seen[3] = wait_for(grand);
    seen[4] = caught(SIGUSR1);
    sigprocmask(SIG_BLOCK, NULL, &s);
    seen[5] = sigismember(&s, SIGHUP) * 10 + sigismember(&s, SIGINT);
    sigpending(&s);
    seen[6] = sigismember(&s, SIGHUP);
    seen[7] = in_folder("a");
    raise(SIGUSR1);
    char *args[] = { self, "exit", "9", NULL };
    pid_t made;
    seen[8] = posix_spawn(&made, self, NULL, NULL, args, environ) == 0 ? wait_for(made) : -1;
    int status = system("exit 8");
    seen[9] = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    grand = vfork();
    if (grand == 0) { execl("/no/such/program", "x", (char *)0); _exit(errno == ENOENT ? 7 : 1); }
    seen[10] = wait_for(grand);
    execl(self, self, "exit", "6", (char *)0);
    _exit(1);
  }
  say("the grandchild begins with the child's action", seen[0]);
  say("and mask", seen[1]);
  say("and moves in its own folder", seen[2]);
  say("its status", seen[3]);
  say("the child has its own action", seen[4]);
  say("mask", seen[5]);
  say("nothing pending", seen[6]);
  say("folder", seen[7]);
  say("posix_spawn", seen[8]);
  say("system", seen[9]);
  say("an exec that fails, one level down", seen[10]);
  say("the child's program", wait_for(pid));
  say("the parent has its own action", caught(SIGUSR1));
  sigset_t s;
  sigprocmask(SIG_BLOCK, NULL, &s);
  say("mask", sigismember(&s, SIGHUP) + sigismember(&s, SIGINT));
  say("folder", !in_folder("a") && !in_folder("b"));
  raise(SIGUSR1);
  printf("handlers ran %d %d\n", seen[14], seen[15]);

  int good = 0;
  for (int i = 0; i < 50; i++) good += chain(2) == 2;
  say("again and again", good);
  pthread_t t[3];
  long sum = 0;
  for (int i = 0; i < 3; i++) pthread_create(&t[i], NULL, of_a_thread, NULL);
  for (int i = 0; i < 3; i++) { void *r; pthread_join(t[i], &r); sum = sum * 10 + (long)r; }
  say("from three threads at once", sum);
  rmdir("a/b");
  rmdir("a");
  return 0;
}
