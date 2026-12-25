// A handler without SA_RESTART ends a futex wait asked by syscall() with EINTR.
#include <errno.h>
#include <linux/futex.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <unistd.h>

static int word;
static atomic_int asleep, handled;
static long answered;
static int why;

static void handler(int sig) { (void)sig; handled++; }

static void *sleeper(void *unused) {
  asleep++;
  do {
    answered = syscall(SYS_futex, &word, FUTEX_WAIT, 0, 0, 0, 0);
    why = errno;
  } while (answered == 0 && !handled);
  return unused;
}

int main(void) {
  struct sigaction action = {.sa_handler = handler};
  sigaction(SIGUSR1, &action, 0);
  pthread_t thread;
  pthread_create(&thread, 0, sleeper, 0);
  while (!asleep) usleep(1000);
  usleep(100000);
  pthread_kill(thread, SIGUSR1);
  pthread_join(thread, 0);
  printf("handled %d, answered %ld, EINTR %d\n", handled, answered, why == EINTR);
  return 0;
}
