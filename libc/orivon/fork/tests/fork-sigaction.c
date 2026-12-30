// build: fork
// limit: 120
// fork() while another thread sets what SIGABRT does, which takes the lock of abort() and then the one of the signal
// actions: fork must take them in the same order.
// covers: f:waitpid
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

#define FORKS 300

static _Atomic int stop;

static void *actions(void *arg) {
  struct sigaction sa = {.sa_handler = SIG_DFL};
  while (!stop) sigaction(SIGABRT, &sa, 0);
  return arg;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, actions, 0);
  int done = 0;
  for (; done < FORKS; done++) {
    pid_t pid = fork();
    if (pid == 0) _exit(0);
    int status;
    if (pid < 0 || waitpid(pid, &status, 0) != pid || status) break;
  }
  stop = 1;
  pthread_join(t, 0);
  printf("%d forks beside sigaction(SIGABRT)\n", done);
  return 0;
}
