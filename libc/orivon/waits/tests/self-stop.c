// build: fork
// A forked child stops itself while its parent waits with WUNTRACED, is continued, and ends: with one thread, with a
// second thread asleep, and with the stop sent by kill, raise, pthread_kill and killpg of a group of its own.
#define _GNU_SOURCE
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
static void *sleeper(void *arg) { for (;;) pause(); return 0; }
static void run(const char *how, int threads) {
  fflush(stdout);
  pid_t pid = fork();
  if (!pid) {
    pthread_t t;
    if (threads) pthread_create(&t, 0, sleeper, 0);
    if (threads > 1) usleep(50000);
    if (how[0] == 'k') kill(getpid(), SIGSTOP);
    else if (how[0] == 'r') raise(SIGSTOP);
    else if (how[0] == 'p') pthread_kill(pthread_self(), SIGSTOP);
    else { setpgid(0, 0); killpg(0, SIGSTOP); }
    _exit(7);
  }
  int status = 0;
  pid_t got = waitpid(pid, &status, WUNTRACED);
  printf("%s, %d threads: stopped %d by %d\n", how, threads + 1, got == pid && WIFSTOPPED(status), WIFSTOPPED(status) ? WSTOPSIG(status) == SIGSTOP : -1);
  kill(pid, SIGCONT);
  got = waitpid(pid, &status, 0);
  printf("%s, %d threads: exited %d with %d\n", how, threads + 1, got == pid && WIFEXITED(status), WIFEXITED(status) ? WEXITSTATUS(status) : -1);
}
int main(void) {
  run("kill", 0); run("raise", 0); run("pthread_kill", 0); run("killpg", 0);
  run("kill", 1); run("kill", 2); run("raise", 2);
  return 0;
}
