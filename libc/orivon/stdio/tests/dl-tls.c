// dlsym() of a thread-local variable of a library answers the asking thread's own, and RTLD_DEFAULT and RTLD_NEXT find functions.
// build: pic
// lib: t
// covers: f:dlsym
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

#ifdef LIB_t
__thread int counter = 9;
int bump(void) { return ++counter; }
size_t strlen(const char *s);
size_t next_len(const char *s) {
  size_t (*n)(const char *) = (size_t (*)(const char *))dlsym(RTLD_NEXT, "strlen");
  return n ? n(s) : 999;
}
#else
static void *h;
static void *other(void *arg) {
  int *p = dlsym(h, "counter");
  int (*bump)(void) = (int (*)(void))dlsym(h, "bump");
  int first = *p;
  *p = 40;
  printf("thread sees %d then %d, address its own %d\n", first, bump(), p != arg);
  return 0;
}
int main(void) {
  h = dlopen("./t.so", RTLD_NOW | RTLD_GLOBAL);
  if (!h) { printf("%s\n", dlerror()); return 1; }
  int *p = dlsym(h, "counter");
  int (*bump)(void) = (int (*)(void))dlsym(h, "bump");
  *p = 20;
  printf("main %d\n", bump());
  pthread_t t;
  pthread_create(&t, 0, other, p);
  pthread_join(t, 0);
  printf("main still %d\n", *p);
  size_t (*len)(const char *) = (size_t (*)(const char *))dlsym(h, "next_len");
  printf("next %zu\n", len("four"));
  size_t (*d)(const char *) = (size_t (*)(const char *))dlsym(RTLD_DEFAULT, "strlen");
  printf("default %d\n", d ? (int)d("abc") : -1);
  return 0;
}
#endif
