// build: eh
// flags: -lffi -lpthread
// limit: 120
// covers: f:siglongjmp f:sigsetjmp
// A million calls through libffi in a program that also has contexts; what they call may switch contexts, jump out, take a signal, make
// closures' calls and call on through libffi as deep as a C function.
#include <ffi.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <ucontext.h>
static ffi_cif cif, none; static ffi_type *types[3] = { &ffi_type_sint32, &ffi_type_sint64, &ffi_type_double };
static long long calls, sum;
static long long down(int n, long long a, double b) {
  long long r = 0; void *v[3]; n--; a++; b += 0.5; v[0] = &n; v[1] = &a; v[2] = &b;
  calls++;
  if (n < 0) return a + (long long)b;
  ffi_call(&cif, FFI_FN(down), &r, v);
  return r + 1;
}
static long long through(int n, long long a, double b) { long long r; void *v[3] = { &n, &a, &b }; ffi_call(&cif, FFI_FN(down), &r, v); return r; }
static ucontext_t here, there; static int steps;
static void step(void) { steps++; swapcontext(&there, &here); steps += 10; }
static void body(void) { for (int i = 0; i < 3; i++) ffi_call(&none, FFI_FN(step), 0, 0); }
static sigjmp_buf out; static void jumps(void) { siglongjmp(out, 5); }
static volatile sig_atomic_t hits; static void hit(int s) { long long r; hits += through(1, 1, 1.0) > 0; }
static void raises(void) { raise(SIGUSR1); }
static void closed(ffi_cif *c, void *r, void **a, void *u) { *(long long *)r = through(*(int *)a[0], *(long long *)a[1], *(double *)a[2]) + 1000; }
static void *thread(void *a) { long long s = 0; for (int i = 0; i < 40000; i++) s += through(1, i, 1.0); return (void *)(long)(s % 100007); }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  ffi_prep_cif(&cif, FFI_DEFAULT_ABI, 3, &ffi_type_sint64, types); ffi_prep_cif(&none, FFI_DEFAULT_ABI, 0, &ffi_type_void, 0);
  static char stack[65536]; getcontext(&there); there.uc_stack.ss_sp = stack; there.uc_stack.ss_size = sizeof stack; there.uc_link = &here; makecontext(&there, body, 0);
  for (int i = 0; i < 4; i++) swapcontext(&here, &there);
  printf("switched below calls %d\n", steps);
  struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a);
  for (int r = 1; r <= 91000; r++) sum += through(10, r, 1.0);
  clock_gettime(CLOCK_MONOTONIC, &b);
  printf("calls %lld sum %lld\n", calls, sum);
  fprintf(stderr, "a call %lld ns\n", ((b.tv_sec - a.tv_sec) * 1000000000LL + b.tv_nsec - a.tv_nsec) / calls);
  long long deep = through(2000, 1, 1.0); printf("deep %lld\n", deep);
  int jumped = 0; for (int i = 0; i < 50000; i++) { int j = sigsetjmp(out, 0); if (j == 0) ffi_call(&none, FFI_FN(jumps), 0, 0); else jumped += j == 5; }
  printf("jumped %d\n", jumped);
  signal(SIGUSR1, hit); for (int i = 0; i < 40000; i++) ffi_call(&none, FFI_FN(raises), 0, 0); printf("signals %d\n", hits);
  void *code; ffi_closure *c = ffi_closure_alloc(sizeof *c, &code); ffi_prep_closure_loc(c, &cif, closed, 0, code);
  long long s = 0; for (int i = 0; i < 40000; i++) { int n = 1; long long v1 = i; double v2 = 1; void *v[3] = { &n, &v1, &v2 }; long long r; ffi_call(&cif, code, &r, v); s += r; }
  printf("closures %lld\n", s); ffi_closure_free(c);
  pthread_t t[3]; for (int i = 0; i < 3; i++) pthread_create(&t[i], 0, thread, 0);
  for (int i = 0; i < 3; i++) { void *r; pthread_join(t[i], &r); printf("thread %ld\n", (long)r); }
  puts("done"); return 0;
}
