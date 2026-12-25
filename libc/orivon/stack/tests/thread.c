// A recursion that never ends in another thread ends the whole program by SIGSEGV.
#include <pthread.h>
#include <stdio.h>

__attribute__((noinline)) static int down(int n) {
  volatile char frame[512];
  frame[n % 512] = 1;
  if (n < 0) return 0;
  return down(n + 1) + frame[n % 512];
}

static void *thread(void *unused) {
  down(0);
  return unused;
}

int main(void) {
  pthread_t t;
  puts("started");
  fflush(stdout);
  pthread_create(&t, NULL, thread, NULL);
  pthread_join(t, NULL);
  puts("not reached");
  return 0;
}
