// build: eh
// flags: -lffi -lpthread
// limit: 60
// Functions made while the program runs (libffi closures) and another thread that computes and makes no call: making, freeing and making
// them again waits for nobody, and that thread always calls the closure that is there now, never the one that was.
#include <ffi.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <unistd.h>
#include <time.h>

_Atomic(void *) given;
atomic_int busy, stop, kind;
_Atomic long long answer;
static void *compute(void *a) {
  atomic_store(&busy, 1);
  while (!atomic_load(&stop)) {
    void *f = atomic_load(&given);
    if (!f) continue;
    long long r = kind == 0 ? ((int (*)(int))f)(5) : (long long)((double (*)(double, long long))f)(1.5, 4);
    atomic_store(&answer, r); atomic_store(&given, 0);
  }
  return a;
}
static long long there(void *f, int k) {
  kind = k; atomic_store(&given, f);
  while (atomic_load(&given)) usleep(100);
  return atomic_load(&answer);
}
static void add(ffi_cif *c, void *r, void **a, void *u) { *(ffi_arg *)r = *(int *)a[0] + (int)(long)u; }
static void mul(ffi_cif *c, void *r, void **a, void *u) { *(double *)r = *(double *)a[0] * *(long long *)a[1] * (int)(long)u; }
static ffi_type *one[] = { &ffi_type_sint }, *two[] = { &ffi_type_double, &ffi_type_sint64 };
static ffi_cif ca, cm;
struct made { ffi_closure *c; void *code; };
static struct made make(int k, long u) {
  struct made m; m.c = ffi_closure_alloc(sizeof(ffi_closure), &m.code);
  if (!m.c || ffi_prep_closure_loc(m.c, k ? &cm : &ca, k ? mul : add, (void *)u, m.code) != FFI_OK) { puts("no closure"); }
  return m;
}
static void *freer(void *a) { ffi_closure_free(a); return 0; }

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  ffi_prep_cif(&ca, FFI_DEFAULT_ABI, 1, &ffi_type_sint, one);
  ffi_prep_cif(&cm, FFI_DEFAULT_ABI, 2, &ffi_type_double, two);
  pthread_t t; pthread_create(&t, 0, compute, 0);
  while (!busy) usleep(1000);
  struct made m = make(0, 10); printf("made %lld\n", there(m.code, 0));
  ffi_closure_free(m.c);
  int right = 0;
  for (int i = 0; i < 400; i++) {
    int k = i % 3 == 0;
    struct made n = make(k, i);
    long long want = k ? (long long)(1.5 * 4 * i) : 5 + i;
    right += there(n.code, k) == want;
    ffi_closure_free(n.c);
  }
  printf("made anew %d right\n", right);
  // Many at once, freed by another thread, and as many again.
  right = 0;
  for (int round = 0; round < 3; round++) {
    static struct made all[250];
    for (int i = 0; i < 250; i++) all[i] = make(i & 1, i + round);
    for (int i = 0; i < 250; i += 7) right += there(all[i].code, i & 1) == ((i & 1) ? (long long)(6.0 * (i + round)) : 5 + i + round);
    for (int i = 0; i < 250; i++) if (i % 50) ffi_closure_free(all[i].c); else { pthread_t f; pthread_create(&f, 0, freer, all[i].c); pthread_join(f, 0); }
  }
  printf("many %d right\n", right);
  struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a);
  right = 0;
  for (int i = 0; i < 5000; i++) { struct made n = make(0, i); right += ((int (*)(int))n.code)(1) == i + 1; ffi_closure_free(n.c); }
  clock_gettime(CLOCK_MONOTONIC, &b);
  fprintf(stderr, "a closure %ld us\n", (long)((b.tv_sec - a.tv_sec) * 1000000 + (b.tv_nsec - a.tv_nsec) / 1000) / 5000);
  printf("again and again %d\n", right);
  stop = 1; pthread_join(t, 0); puts("end"); return 0;
}
