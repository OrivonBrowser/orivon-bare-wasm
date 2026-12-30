// build: fork
// vfork in a program with threads leaves the parent's libc as it was: its thread id, its other threads, its locks.
// covers: f:execlp f:pthread_rwlock_unlock f:pthread_rwlock_wrlock
#define _GNU_SOURCE
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_rwlock_t rw = PTHREAD_RWLOCK_INITIALIZER;
static volatile int stop, handled, forked;
static void handler(int s) { handled++; }
static void atfork(void) { forked++; }
static void *worker(void *a) {
  while (!stop) { pthread_mutex_lock(&lock); free(malloc(100)); pthread_mutex_unlock(&lock); usleep(1000); }
  return (void *)7;
}
static void *quick(void *a) { return a; }
int main(void) {
  signal(SIGUSR1, handler);
  pthread_atfork(atfork, atfork, atfork);
  pthread_t t, u;
  pthread_create(&t, 0, worker, 0);
  for (int i = 0; i < 3; i++) {
    // A thread that ends while the child has the memory.
    pthread_t passing; pthread_create(&passing, 0, quick, 0);
    pid_t pid = vfork();
    if (!pid) { execlp("true", "true", (char *)0); _exit(127); }
    int status = 0; waitpid(pid, &status, 0);
    pthread_join(passing, 0);
    printf("vfork %d: child ended %d\n", i, WIFEXITED(status) ? WEXITSTATUS(status) : -1);
    void *got = 0; int e = pthread_create(&u, 0, quick, (void *)3); pthread_join(u, &got);
    printf("a new thread: %d %d\n", e, got == (void *)3);
    pthread_rwlock_rdlock(&rw); pthread_rwlock_unlock(&rw);
    printf("rwlock: %d\n", pthread_rwlock_wrlock(&rw) == 0); pthread_rwlock_unlock(&rw);
    raise(SIGUSR1); pthread_kill(pthread_self(), SIGUSR1); kill(getpid(), SIGUSR1); usleep(10000);
    printf("signals handled: %d, atfork handlers run: %d\n", handled, forked); handled = 0; fflush(stdout);
  }
  stop = 1; void *got = 0; pthread_join(t, &got);
  printf("worker joined: %d\n", got == (void *)7);
  return 0;
}
