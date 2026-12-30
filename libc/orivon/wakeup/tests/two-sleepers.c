// build: fork
// Two threads wait on one semaphore; a signal without SA_RESTART reaches one of them as it is posted. The post is not
// lost with the thread that leaves for the signal: the other one takes it.
// covers: f:sem_post f:sem_wait
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include "watch.h"

static sem_t sem, took;
static volatile int leaving;

static void heard(int sig) { (void)sig; }

static void *interrupted(void *arg) {
  (void)arg;
  while (!leaving) {
    // EINTR: it asks again at once, and so stands in the queue before the other one as often as after it.
    if (sem_wait(&sem) == 0) sem_post(&took);
    else if (errno != EINTR) exit(3);
  }
  return 0;
}

static void *steady(void *arg) {
  (void)arg;
  sigset_t all;
  sigemptyset(&all);
  sigaddset(&all, SIGUSR1);
  pthread_sigmask(SIG_BLOCK, &all, 0);
  while (!leaving) if (sem_wait(&sem) == 0) sem_post(&took);
  return 0;
}

// Sends the signal at moments that have nothing to do with the posts, among them just before the thread sleeps.
static pthread_t target;
static void *spray(void *arg) {
  (void)arg;
  for (unsigned n = 1; !leaving; n = n * 75 % 65537) {
    pthread_kill(target, SIGUSR1);
    napping(n % 200 * 1000);
  }
  return 0;
}

static int body(long rounds) {
  struct sigaction act = { .sa_handler = heard };
  sigaction(SIGUSR1, &act, 0);
  sem_init(&sem, 0, 0);
  sem_init(&took, 0, 0);
  pthread_t a, b, c;
  pthread_create(&a, 0, interrupted, 0);
  pthread_create(&b, 0, steady, 0);
  target = a;
  pthread_create(&c, 0, spray, 0);
  unsigned n = 7;
  for (long i = 0; i < rounds; i++) {
    n = n * 75 % 65537;
    if (n & 1) napping(n % 100 * 1000);
    sem_post(&sem);
    while (sem_wait(&took)) {}
    (*progress)++;
  }
  leaving = 1;
  pthread_join(c, 0);
  sem_post(&sem); sem_post(&sem);
  pthread_join(a, 0);
  pthread_join(b, 0);
  return 0;
}

int main(int argc, char **argv) { return watched("two-sleepers", body, rounds_of(argc, argv, 3000)); }
