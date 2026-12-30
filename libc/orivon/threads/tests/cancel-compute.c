// Asynchronous cancellation of a thread that only computes.
// covers: b:42
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
static volatile int started; static volatile long spin;
static void *asyncer(void *a) { pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, 0); started = 1; for (;;) spin++; return 0; }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(20); pthread_t t; void *r;
  pthread_create(&t, 0, asyncer, 0); while (!started) usleep(1000); usleep(20000); printf("cancel %d\n", pthread_cancel(t));
  struct timespec d; clock_gettime(CLOCK_REALTIME, &d); d.tv_sec += 5; int j = pthread_timedjoin_np(t, &r, &d);
  printf("computing thread %s\n", !j && r == PTHREAD_CANCELED ? "canceled" : "STILL RUNNING"); return 0;
}
