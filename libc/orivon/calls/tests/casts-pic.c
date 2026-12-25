// build: pic
// env: ORIVON_NULL_CHECKS=1
// lib: other
// flags: -ldl
// Calls of another type across a library opened by dlopen, both ways, and from a thread.
#include <stdio.h>

#ifdef LIB_other
int plus(int a) { return a + 100; }
typedef int (*two)(int, int);
int calls(void (*given)(void)) { return ((two)given)(1, 2); }
#else
#include <dlfcn.h>
#include <pthread.h>

static int mine(int a) { return a * 7; }
static int (*volatile plus)(int, int);

static void *thread(void *unused) {
  printf("thread %d\n", plus(2, 3));
  return 0;
}

int main(void) {
  void *library = dlopen("./other.so", RTLD_NOW);
  if (!library) return 1;
  plus = (int (*)(int, int))dlsym(library, "plus");
  int (*calls)(void (*)(void)) = (int (*)(void (*)(void)))dlsym(library, "calls");
  printf("into the library %d\n", plus(1, 2));
  printf("out of it %d\n", calls((void (*)(void))mine));
  pthread_t started;
  pthread_create(&started, 0, thread, 0);
  pthread_join(started, 0);
  return 0;
}
#endif
