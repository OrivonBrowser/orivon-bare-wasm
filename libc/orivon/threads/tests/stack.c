// The stack a thread is told it has, and how deep it gets in the one it asked for.
// covers: f:pthread_getattr_np
#define _GNU_SOURCE
#include <pthread.h>
#include <errno.h>
#include <stdio.h>
#include <unistd.h>
static const char *E(int e) { return e == 0 ? "0" : e == EINVAL ? "EINVAL" : "other"; }
#define P(l, x) printf(l " %s\n", E(x))
static int depth(int n, int want) { volatile char pad[4096]; pad[0] = n; pad[4095] = n; if (n >= want) return n; int r = depth(n + 1, want); return r + pad[0] - (char)n; }
static void *recurse(void *a) { return (void *)(long)depth(0, (long)a); }
static void *mine(void *a) {
  pthread_attr_t at; void *lo; size_t sz, g; int d; char here;
  if (pthread_getattr_np(pthread_self(), &at)) return (void *)-1L;
  pthread_attr_getstack(&at, &lo, &sz); pthread_attr_getguardsize(&at, &g); pthread_attr_getdetachstate(&at, &d);
  long *o = a; o[0] = &here >= (char *)lo && &here < (char *)lo + sz; o[1] = sz >= o[4]; o[2] = d; o[3] = sz < o[4] * 2 + (4 << 20); pthread_attr_destroy(&at); return 0;
}
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(40); pthread_t t; void *r;
  { long o[5] = { 0, 0, 0, 0, 3 << 20 }; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, o[4]); pthread_create(&t, &a, mine, o); pthread_join(t, &r); printf("getattr_np: %ld, local inside %ld, size enough %ld, joinable %ld, not huge %ld\n", (long)r, o[0], o[1], (long)!o[2], o[3]); pthread_attr_destroy(&a);
    pthread_attr_t m; void *lo; size_t sz; char here; P("getattr_np main", pthread_getattr_np(pthread_self(), &m)); pthread_attr_getstack(&m, &lo, &sz); printf("main: local inside %d\n", &here >= (char *)lo && &here < (char *)lo + sz); pthread_attr_destroy(&m); }
  { pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 64 << 20);
    P("create recursion", pthread_create(&t, &a, recurse, (void *)12000L)); pthread_join(t, &r); printf("47MB deep %ld\n", (long)r); pthread_attr_destroy(&a); }
  return 0;
}
