// Thread-specific data and its destructors, run in rounds; the main thread ending before the others.
// covers: f:pthread_key_create f:pthread_key_delete f:pthread_setspecific f:pthread_getspecific f:pthread_once
#include <pthread.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
static const char *E(int e) { return e == 0 ? "0" : e == EINVAL ? "EINVAL" : e == EAGAIN ? "EAGAIN" : "other"; }
static pthread_key_t k, again, two; static int rounds, calls, order, seen_null; static pthread_once_t once = PTHREAD_ONCE_INIT; static int inits; static volatile int slow;
static void plain(void *v) { calls++; seen_null = pthread_getspecific(k) == 0; order = (int)(long)v; }
static void redo(void *v) { rounds++; pthread_setspecific(again, v); }
static void init(void) { usleep(30000); inits++; slow = 1; }
static void *caller(void *a) { pthread_once(&once, init); return (void *)(long)slow; }
static void *sets(void *a) { long v = (long)a; if (pthread_getspecific(k)) return (void *)1; pthread_setspecific(k, a); usleep(2000); return (void *)(long)(pthread_getspecific(k) != a); }
static void *redoer(void *a) { pthread_setspecific(again, (void *)1); return 0; }
static void *nuller(void *a) { pthread_setspecific(k, (void *)1); pthread_setspecific(k, 0); return 0; }
static void *late(void *a) { usleep(100000); printf("thread still runs after main ended; key value %ld\n", (long)pthread_getspecific(k)); return 0; }
static void mainkey(void *v) { printf("main's destructor ran with %ld\n", (long)v); }
static void bye(void) { puts("atexit after the last thread"); }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(20); pthread_t t[32]; void *r;
  printf("create %s\n", E(pthread_key_create(&k, plain))); printf("unset is null %d\n", pthread_getspecific(k) == 0);
  printf("set %s\n", E(pthread_setspecific(k, (void *)9))); printf("get %ld\n", (long)pthread_getspecific(k));
  long wrong = 0; for (int i = 0; i < 32; i++) pthread_create(&t[i], 0, sets, (void *)(long)(100 + i)); for (int i = 0; i < 32; i++) { pthread_join(t[i], &r); wrong += (long)r; }
  printf("32 threads wrong %ld, destructors %d, value null inside %d, main keeps %ld\n", wrong, calls, seen_null, (long)pthread_getspecific(k));
  calls = 0; pthread_create(&t[0], 0, nuller, 0); pthread_join(t[0], 0); printf("null value, no destructor: %d\n", calls);
  pthread_key_create(&again, redo); pthread_create(&t[0], 0, redoer, 0); pthread_join(t[0], 0); printf("a destructor that sets again ran %d rounds, limit %d\n", rounds, PTHREAD_DESTRUCTOR_ITERATIONS);
  printf("delete %s\n", E(pthread_key_delete(k))); calls = 0;
  static pthread_key_t many[2000]; int n = 0, e = 0; while (n < 2000 && !(e = pthread_key_create(&many[n], 0))) n++;
  printf("at least 128 keys %d, then %s\n", n >= 127, E(e)); int same = 0; for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) same += many[i] == many[j]; printf("duplicates %d\n", same);
  for (int i = 0; i < n; i++) pthread_setspecific(many[i], (void *)(long)(i + 1)); int bad = 0; for (int i = 0; i < n; i++) bad += pthread_getspecific(many[i]) != (void *)(long)(i + 1); printf("all kept %d\n", !bad);
  for (int i = 0; i < n; i++) pthread_key_delete(many[i]); printf("key again %s, starts null %d\n", E(pthread_key_create(&two, 0)), pthread_getspecific(two) == 0); pthread_key_delete(two);
  int ran = 0; for (int i = 0; i < 16; i++) pthread_create(&t[i], 0, caller, 0); for (int i = 0; i < 16; i++) { pthread_join(t[i], &r); ran += (long)r; }
  printf("once %d, all saw it finished %d, again %d %d\n", inits, ran == 16, pthread_once(&once, init), inits);
  atexit(bye); pthread_key_create(&k, mainkey); pthread_setspecific(k, (void *)4); pthread_t x; pthread_create(&x, 0, late, 0); pthread_detach(x);
  pthread_exit(0);
}
