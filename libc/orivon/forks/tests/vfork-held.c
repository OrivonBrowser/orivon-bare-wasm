// build: eh
// covers: f:vfork f:kill
// limit: 60
// A signal for a vfork child that waits for a vfork child of its own runs the child's handler once it goes on, however long that takes, and one for the
// first parent the parent's; neither reaches the one that runs meanwhile.
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile pid_t child, parent;
static volatile int phase, seen[8];
static volatile sig_atomic_t in_parent, in_child, in_grandchild;

static void of_parent (int s) { (void)s; in_parent++; }
static void of_child (int s) { (void)s; in_child += phase == 2; }
static void of_grandchild (int s) { (void)s; in_grandchild++; }

static void *sends (void *arg) {
  sigset_t all;
  sigfillset(&all);
  pthread_sigmask(SIG_BLOCK, &all, NULL);
  while (phase != 1) usleep(1000);
  seen[0] = kill(child, SIGTERM);
  seen[1] = kill(parent, SIGUSR1);
  seen[2] = kill(child, SIGURG);
  return arg;
}

int main (void) {
  parent = getpid();
  signal(SIGTERM, of_parent);
  signal(SIGUSR1, of_parent);
  pthread_t t;
  pthread_create(&t, NULL, sends, NULL);
  pid_t pid = vfork();
  if (pid == 0) {
    child = getpid();
    signal(SIGTERM, of_child);
    signal(SIGUSR1, of_child);
    pid_t grand = vfork();
    if (grand == 0) {
      signal(SIGTERM, of_grandchild);
      signal(SIGUSR1, of_grandchild);
      phase = 1;
      struct timespec left = { 4, 0 };
      seen[3] = nanosleep(&left, NULL);
      seen[4] = in_child + in_grandchild + in_parent;
      raise(SIGTERM);
      phase = 2;
      _exit(3);
    }
    getppid();
    int status = 0;
    while (waitpid(grand, &status, 0) < 0 && errno == EINTR) {}
    seen[5] = WEXITSTATUS(status);
    _exit(in_child);
  }
  int status = 0;
  while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
  pthread_join(t, NULL);
  printf("sent: %d %d %d\n", seen[0], seen[1], seen[2]);
  printf("the grandchild slept on: %d, and no handler had run: %d\n", seen[3], seen[4]);
  printf("its own signal: %d, its status %d\n", (int)in_grandchild, seen[5]);
  printf("the child's handler ran after: %d\n", WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status));
  printf("the parent's: %d\n", (int)in_parent);
  return 0;
}
