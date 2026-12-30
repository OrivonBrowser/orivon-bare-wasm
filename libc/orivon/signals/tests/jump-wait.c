// build: fork
// limit: 60
// A handler that leaves by siglongjmp is obeyed by a wait that comes right after the signal arrived, while the program
// computed: a semaphore nobody posts must not hold it.
// covers: f:fork f:getppid f:kill
#include <semaphore.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static sigjmp_buf out;
static void jump (int s) { (void)s; siglongjmp (out, 1); }

// The child's signal is sent before this returns, and no call is made until then: it waits for the next one.
static volatile int *sent;
static void send (void)
{
  *sent = 0;
  if (!fork ()) { kill (getppid (), SIGUSR1); *sent = 1; _exit (0); }
}
static void compute (void) { while (!*sent); }

int main (void)
{
  setvbuf (stdout, 0, _IOLBF, 0);
  static sem_t sem;
  sem_init (&sem, 0, 0);
  // Not a timer of its own: a program that arms one is interrupted while it computes.
  sent = mmap (0, sizeof *sent, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  signal (SIGUSR1, jump);
  if (!sigsetjmp (out, 1)) {
    send ();
    compute ();
    sem_wait (&sem);
    printf ("woke without a post\n");
  } else printf ("jumped out\n");
  return 0;
}
