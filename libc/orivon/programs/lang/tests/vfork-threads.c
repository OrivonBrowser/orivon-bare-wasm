// vfork in a program with threads, as Tcl (a pipe, once its notifier thread runs) and CPython's subprocess do it: no
// pthread_atfork handler runs, and the parent's locks, condition variables and threads are as they were afterwards.
// build: fork
// covers: f:pthread_cond_broadcast f:pthread_join
#define _GNU_SOURCE
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static int prepared, parented, childed;
static void prepare (void) { prepared++; }
static void parent (void) { parented++; }
static void child (void) { childed++; }

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static int wanted, answered, over;

static void *answer (void *unused) {
  (void)unused;
  pthread_mutex_lock(&lock);
  while (!over) {
    if (answered < wanted) { answered = wanted; pthread_cond_broadcast(&changed); }
    else pthread_cond_wait(&changed, &lock);
  }
  pthread_mutex_unlock(&lock);
  return unused;
}

static void *nothing (void *arg) { return arg; }

int main (int argc, char **argv) {
  if (argc > 1) return 7;
  pthread_atfork(prepare, parent, child);
  pthread_t helper;
  pthread_create(&helper, NULL, answer, NULL);
  for (int round = 1; round <= 3; round++) {
    pid_t pid = vfork();
    if (pid == 0) {
      char *args[] = { "/proc/self/exe", "child", NULL };
      execv("/proc/self/exe", args);
      _exit(127);
    }
    int status = 0;
    waitpid(pid, &status, 0);
    pthread_mutex_lock(&lock);
    wanted++;
    pthread_cond_broadcast(&changed);
    while (answered < wanted) pthread_cond_wait(&changed, &lock);
    pthread_mutex_unlock(&lock);
    pthread_t other;
    void *back = NULL;
    int made = pthread_create(&other, NULL, nothing, &round) == 0 && pthread_join(other, &back) == 0;
    printf("round %d: child ended %d, the helper answered, a new thread ran %d, the helper is there %d\n", round,
      WEXITSTATUS(status), made && back == &round, pthread_kill(helper, 0) == 0);
    fflush(stdout);
  }
  printf("atfork handlers run: %d %d %d\n", prepared, parented, childed);
  pthread_mutex_lock(&lock);
  over = 1;
  pthread_cond_broadcast(&changed);
  pthread_mutex_unlock(&lock);
  printf("joined: %d\n", pthread_join(helper, NULL) == 0);
  return 0;
}
