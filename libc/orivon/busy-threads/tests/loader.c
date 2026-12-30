// build: pic
// flags: -ldl -lpthread
// lib: one two
// covers: f:dlsym f:dlopen f:dlclose f:dladdr f:pthread_create f:pthread_join
// limit: 60
// The loader while another thread computes and makes no call: nothing waits for that thread, and it can call what the others found, the
// moment it is given the address.
#ifdef LIB_one
int state = 100;
int one_add(int x) { return x + state++; }
double one_half(double x) { return x / 2; }
static int hidden(int x) { return x * 3; }
int (*one_pointer(void))(int) { return hidden; }
_Thread_local int mine = 7;
int one_mine(int x) { mine += x; return mine; }
#elif defined LIB_two
int two_state;
int two_add(int x) { return x + 1000 + two_state++; }
long long two_wide(long long a, int b) { return a * b; }
#else
#include <dlfcn.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int never_named(int x) { return x + 1; }
int never_named2(int x) { return x + 2; }
double never_named3(double x) { return x * 4; }
_Atomic(void *) given;
atomic_int kind, busy, stop;
_Atomic long long answer;
_Atomic long turns;
static void *compute(void *a) {
  atomic_store(&busy, 1);
  while (!atomic_load(&stop)) {
    atomic_fetch_add(&turns, 1);
    void *f = atomic_load(&given);
    if (!f) continue;
    long long r = 0;
    switch (atomic_load(&kind)) {
      case 0: r = ((int (*)(int))f)(5); break;
      case 1: r = (long long)(((double (*)(double))f)(5) * 100); break;
      case 2: r = ((long long (*)(long long, int))f)(1LL << 40, 3); break;
      case 3: r = ((int (*(*)(void))(int))f)()(5); break;
    }
    atomic_store(&answer, r);
    atomic_store(&given, 0);
  }
  return a;
}
static long long there(void *f, int k) {
  atomic_store(&kind, k); atomic_store(&given, f);
  while (atomic_load(&given)) usleep(500);
  return atomic_load(&answer);
}
static void *nothing(void *a) { return (char *)a + 1; }
static void *ask(void *a) { int (*f)(int) = (int (*)(int))dlsym(RTLD_DEFAULT, "never_named2"); return (void *)(long)(f ? f(40) : -1); }

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  pthread_t t; pthread_create(&t, 0, compute, 0);
  while (!atomic_load(&busy)) usleep(1000);
  void *f = dlsym(RTLD_DEFAULT, "never_named");
  printf("found %d, there %lld\n", f ? ((int (*)(int))f)(0) : -1, there(f, 0));
  pthread_t u; void *r;
  pthread_create(&u, 0, ask, 0); pthread_join(u, &r); printf("another thread found %ld\n", (long)r);
  f = dlsym(RTLD_DEFAULT, "never_named3"); printf("a double there %lld\n", there(f, 1));
  void *one = dlopen("./one.so", RTLD_NOW); printf("open %d\n", one != 0);
  int l1 = ((int (*)(int))dlsym(one, "one_add"))(1); long long l2 = there(dlsym(one, "one_add"), 0);
  printf("lib here %d there %lld\n", l1, l2);
  printf("half there %lld\n", there(dlsym(one, "one_half"), 1));
  printf("static function there %lld\n", there(dlsym(one, "one_pointer"), 3));
  int (*mine)(int) = (int (*)(int))dlsym(one, "one_mine");
  int m1 = mine(1); long long m2 = there((void *)mine, 0); int m3 = mine(1);
  printf("thread local here %d there %lld here %d\n", m1, m2, m3);
  Dl_info info; int in = dladdr((void *)mine, &info); printf("dladdr %d %s\n", in, info.dli_sname);
  void *two = dlopen("./two.so", RTLD_NOW | RTLD_GLOBAL); printf("second %d\n", two != 0);
  printf("wide there %lld\n", there(dlsym(two, "two_wide"), 2));
  pthread_create(&u, 0, nothing, (void *)41L); pthread_join(u, &r); printf("thread %ld\n", (long)r);
  int same = 0;
  for (int i = 0; i < 50; i++) {
    void *h = dlopen("./two.so", RTLD_NOW); same += h == two; dlclose(h);
  }
  printf("opened again %d\n", same);
  int ok = 0;
  printf("close %d\n", dlclose(two));
  for (int i = 0; i < 40; i++) {
    void *h = dlopen("./two.so", RTLD_NOW);
    int (*add)(int) = (int (*)(int))dlsym(h, "two_add");
    int a = add(1), b = (int)there((void *)add, 0);
    ok += a == 1001 && b == 1006;
    dlclose(h);
  }
  printf("fresh each time %d\n", ok);
  char *grown = malloc(40 << 20); grown[(40 << 20) - 1] = 1; printf("grown %d\n", grown[(40 << 20) - 1]); free(grown);
  long before = atomic_load(&turns); usleep(20000); printf("still computing %d\n", atomic_load(&turns) > before);
  atomic_store(&stop, 1); pthread_join(t, 0); puts("end");
  return 0;
}
#endif
