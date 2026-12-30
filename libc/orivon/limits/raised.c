// How far a family may go in programs, threads and shared memory: run it in a site with and without capabilities.resources
// declared (build with a fork build; arguments: how many children, threads and MiB to try at most).
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
static pthread_mutex_t hold = PTHREAD_MUTEX_INITIALIZER;
static void *held(void *a) { pthread_mutex_lock(&hold); pthread_mutex_unlock(&hold); return a; }
int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0);
  int most_kids = argc > 1 ? atoi(argv[1]) : 1000, most_threads = argc > 2 ? atoi(argv[2]) : 2000, most_mib = argc > 3 ? atoi(argv[3]) : 2048;
  static pid_t kid[5000]; int kids = 0; errno = 0;
  while (kids < most_kids) { pid_t p = fork(); if (p == 0) { pause(); _exit(0); } if (p < 0) break; kid[kids++] = p; }
  printf("children %d then %s\n", kids, kids < most_kids ? strerror(errno) : "stopped");
  for (int i = 0; i < kids; i++) kill(kid[i], SIGKILL);
  while (wait(0) > 0) ;
  static pthread_t t[5000]; int made = 0, why = 0; pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 1 << 16);
  pthread_mutex_lock(&hold);
  while (made < most_threads) { why = pthread_create(&t[made], &at, held, 0); if (why) break; made++; }
  printf("threads %d then %s\n", made, made < most_threads ? strerror(why) : "stopped");
  if (argc > 4) sleep(atoi(argv[4]));
  pthread_mutex_unlock(&hold);
  for (int i = 0; i < made; i++) pthread_join(t[i], 0);
  int mib = 0; void *m[2100];
  while (mib < most_mib) { m[mib] = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); if (m[mib] == MAP_FAILED) break; *(char *)m[mib] = 1; mib++; }
  printf("shared %d MiB then %s\n", mib, mib < most_mib ? strerror(errno) : "stopped");
  for (int i = 0; i < mib; i++) munmap(m[i], 1 << 20);
  pid_t p = fork(); if (p == 0) _exit(0); printf("after: %s\n", p > 0 ? "ok" : strerror(errno));
  return 0;
}
