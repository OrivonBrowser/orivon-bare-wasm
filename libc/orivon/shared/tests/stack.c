// The stack a program is told of, and a recursion that guards itself with it: what Linux does with 8 MiB, the host does
// with less, and both stop by their own check.
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#define SAY(x) printf("%s %d\n", #x, (int)(x))

static char *low;
static int stopped;
__attribute__((noinline)) static int deeper(int n) {
  volatile char frame[96];
  frame[n % 96] = 1;
  if ((char *)frame < low) { stopped = 1; return n; }
  int depth = deeper(n + 1);
  return depth + frame[n % 96] - 1;
}

static void look(void) {
  pthread_attr_t attr;
  void *base;
  size_t size;
  struct rlimit limit;
  char here;
  SAY(pthread_getattr_np(pthread_self(), &attr));
  SAY(pthread_attr_getstack(&attr, &base, &size));
  SAY(getrlimit(RLIMIT_STACK, &limit));
  SAY(limit.rlim_cur >= 128 << 10 && limit.rlim_cur <= 8 << 20);
  SAY(size <= limit.rlim_cur);
  SAY(&here >= (char *)base && &here < (char *)base + size);
  // What a guard does: stop 64 kB before the lowest address it was told of.
  low = (char *)base + (64 << 10);
  stopped = 0;
  deeper(0);
  SAY(stopped);
  pthread_attr_destroy(&attr);
}

static void *thread(void *unused) {
  look();
  return unused;
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  puts("--- first thread");
  look();
  puts("--- a thread");
  pthread_t t;
  SAY(pthread_create(&t, NULL, thread, NULL));
  SAY(pthread_join(t, NULL));
  return 0;
}
