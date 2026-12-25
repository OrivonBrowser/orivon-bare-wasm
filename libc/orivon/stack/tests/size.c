// The stack is what the limit says it is: 8 MiB, told by every road, and there to be used, in the first thread and in one
// pthread_create made.
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>
#define SAY(x) printf("%s %ld\n", #x, (long)(x))

__attribute__((noinline)) static int use(int frames) {
  volatile char frame[4096];
  memset((char *)frame, frames & 1, sizeof frame);
  if (frames == 0) return 0;
  return use(frames - 1) + frame[frames % 4096];
}

static void look(void) {
  pthread_attr_t attr;
  void *base;
  size_t size;
  struct rlimit limit;
  SAY(getrlimit(RLIMIT_STACK, &limit));
  SAY(limit.rlim_cur == 8 << 20);
  SAY(pthread_getattr_np(pthread_self(), &attr));
  SAY(pthread_attr_getstack(&attr, &base, &size));
  SAY(size > 7 << 20 && size <= 9 << 20);
  pthread_attr_destroy(&attr);
  SAY(use(1800));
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
