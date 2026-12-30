// A library loaded while threads run: its thread-local data, constructors in order, dlopen from threads, atexit and destructors.
// build: pic
// lib: la
// covers: f:dlopen f:dlsym f:dlclose f:dlerror f:dladdr f:dl_iterate_phdr f:pthread_create
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <link.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef LIB_la
static __thread int tl = 100;
static __thread char big[4096];
int lib_count;
__attribute__((constructor(101))) static void c1(void) { printf("lib ctor 101\n"); lib_count += 1; }
__attribute__((constructor(102))) static void c2(void) { printf("lib ctor 102\n"); lib_count += 10; }
__attribute__((constructor)) static void c3(void) { printf("lib ctor default\n"); lib_count += 100; }
__attribute__((destructor)) static void d1(void) { printf("lib dtor\n"); fflush(stdout); }
int bump(void) { big[tl % 4000]++; return ++tl; }
int *tladdr(void) { return &tl; }
void say(const char *s) { printf("%s|", s); }
static void ex(void) { printf("lib atexit\n"); }
void reg(void) { atexit(ex); }
extern int main_value(void);
int call_main(void) { return main_value() + 1; }
#else
int main_value(void) { return 41; }
static int (*bump)(void); static int *(*tladdr)(void);
static pthread_barrier_t bar;
static int res[4]; static int *addr[4];
static void *early(void *a) { int i = (long)a; pthread_barrier_wait(&bar); pthread_barrier_wait(&bar); bump(); res[i] = bump(); addr[i] = tladdr(); pthread_barrier_wait(&bar); return 0; }
static void *late(void *a) { bump(); printf("late thread bump %d\n", bump()); return 0; }
static void *opener(void *a) { for (int i = 0; i < 20; i++) { void *h = dlopen("./la.so", RTLD_NOW); if (!h || !dlsym(h, "bump")) return "bad"; dlclose(h); } return 0; }
static int cnt(struct dl_phdr_info *i, size_t n, void *d) { if (i->dlpi_name && strstr(i->dlpi_name, "la.so")) ++*(int *)d; return 0; }
int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  pthread_t t[4]; pthread_barrier_init(&bar, 0, 4);
  for (long i = 0; i < 3; i++) pthread_create(&t[i], 0, early, (void *)i);
  pthread_barrier_wait(&bar);
  printf("noload before %d\n", dlopen("./la.so", RTLD_NOW | RTLD_NOLOAD) != 0);
  void *h = dlopen("./la.so", RTLD_NOW | RTLD_GLOBAL); if (!h) { printf("fail %s\n", dlerror()); return 1; }
  printf("noload after %d same %d\n", dlopen("./la.so", RTLD_NOW | RTLD_NOLOAD) == h, dlopen("./la.so", RTLD_LAZY) == h);
  bump = dlsym(h, "bump"); tladdr = dlsym(h, "tladdr");
  printf("count %d\n", *(int *)dlsym(h, "lib_count"));
  pthread_barrier_wait(&bar); bump(); printf("main bump %d\n", bump());
  pthread_barrier_wait(&bar);
  for (int i = 0; i < 3; i++) pthread_join(t[i], 0);
  printf("threads %d %d %d distinct %d\n", res[0], res[1], res[2], addr[0] != addr[1] && addr[1] != addr[2] && addr[0] != tladdr());
  pthread_create(&t[3], 0, late, 0); pthread_join(t[3], 0);
  void (*say)(const char *) = dlsym(h, "say"); printf("a|"); say("b"); printf("c\n");
  int (*cm)(void) = dlsym(h, "call_main"); printf("callback %d\n", cm ? cm() : -1);
  Dl_info di; int r = dladdr((void *)say, &di); printf("dladdr %d %s %d\n", r != 0, r && di.dli_sname ? di.dli_sname : "?", r && di.dli_fname && strstr(di.dli_fname, "la.so") != 0);
  int n = 0; dl_iterate_phdr(cnt, &n); printf("phdr %d\n", n);
  printf("default finds %d\n", dlsym(RTLD_DEFAULT, "bump") != 0);
  dlerror(); void *x = dlsym(h, "nothing"); char *e = dlerror(); int has = e && strstr(e, "nothing") != 0; int again = dlerror() == 0; printf("missing %d err %d again %d\n", x == 0, has, again);
  { int a = dlopen("./none.so", RTLD_NOW) == 0; int b = dlerror() != 0; printf("nofile %d %d\n", a, b); }
  { FILE *f = fopen("junk.so", "w"); fputs("junk", f); fclose(f); int a = dlopen("./junk.so", RTLD_NOW) == 0; int b = dlerror() != 0; printf("junk %d %d\n", a, b); unlink("junk.so"); }
  printf("self %d\n", dlsym(dlopen(0, RTLD_NOW), "printf") != 0);
  pthread_t o[3]; for (int i = 0; i < 3; i++) pthread_create(&o[i], 0, opener, 0); int bad = 0; for (int i = 0; i < 3; i++) { void *v; pthread_join(o[i], &v); bad += v != 0; } printf("openers bad %d\n", bad);
  ((void (*)(void))dlsym(h, "reg"))();
  printf("end\n");
  return 0;
}
#endif
