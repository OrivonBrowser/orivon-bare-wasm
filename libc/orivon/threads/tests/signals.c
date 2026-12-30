// What the table says of signals and threads: a thread that only computes hears one at its next call, and a sleep goes on after a handler.
// linux: no, the two rows say where this differs from Linux
// covers: w:thread_signal w:thread_sleep
#include <pthread.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <wasi/api_wasix.h>
static volatile int heard, stop, go; static volatile pthread_t where;
static void on(int s) { heard++; where = pthread_self(); }
static long ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static void *computer(void *a) { go = 1; while (!stop) ; getppid(); sched_yield(); usleep(1000); printf("after a call %d, in that thread %d\n", heard, pthread_equal(where, pthread_self()) != 0); return 0; }
static pthread_t m; static void *kick(void *a) { usleep(100000); pthread_kill(m, SIGUSR1); return 0; }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(20); signal(SIGUSR1, on); pthread_t t;
  pthread_create(&t, 0, computer, 0); while (!go) usleep(1000); printf("kill %d\n", pthread_kill(t, SIGUSR1)); usleep(100000); stop = 1; pthread_join(t, 0);
  heard = 0; m = pthread_self(); pthread_create(&t, 0, kick, 0); long s = ms(); struct timespec d = { 0, 600000000 }, rem = { 0 }; int r = __wasi_thread_sleep(600000000); long el = ms() - s;
  printf("thread_sleep %d, handler %d, slept it all %d\n", r, heard, el >= 590); pthread_join(t, 0);
  return 0;
}
