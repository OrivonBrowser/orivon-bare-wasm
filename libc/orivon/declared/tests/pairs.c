// build: eh
// flags: libc/orivon/declared/defined/pairs.c -Wno-implicit-function-declaration -Wno-implicit-int
// native: -m32
// Functions declared otherwise than ../defined/pairs.c defines them, by name and through a pointer of the same type: what a 32-bit Linux makes of each call.
#include <math.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

extern int f_nothing (int, int);
extern void f_none (int);
extern void f_one (int, int, int);
extern long long f_first (int);
extern int f_two ();
extern void f_five ();
extern int f_void (int);
extern int f_name (int);
extern int f_byte (), f_short ();
extern void f_wide (int);
extern int f_wide_last ();
extern int f_long (long long);
extern double f_double ();
extern float f_half (float);
extern double f_float (double);
extern int f_old ();
extern float f_result (int, int);
extern double f_small (int);
extern void f_text (int);
extern int f_call ();
extern int f_more ();
extern int f_weak ();
extern void *f_where ();
extern void f_strict ();
extern void f_say ();
extern int f_sum ();
extern double f_mean ();
extern int f_pad ();

static int plus (int a) { return a + 100; }
static jmp_buf back;
static int leap (int a) { longjmp(back, a); }
static int inside (a, b) int a; long long b; { printf("inside %d %d\n", a, (int)b); return a; }
static void *thread (void *unused) { f_one(8, 9, 10); f_say("thread %d %s\n", 3, "text"); return unused; }
static void handler (int signal) { f_two(signal, 1, 2); f_say("handler %d\n", signal); }

#define SAY(...) do { printf(__VA_ARGS__); fflush(stdout); } while (0)
// Each call by its name, then through a pointer.
#define BOTH(f, type, call) do { { type = f; (void)p; SAY("name: "); call(f); } { type = f; SAY("pointer: "); call(p); } } while (0)
#define C1(f) f(1, 2)
#define C2(f) f(5)
#define C3(f) f(1, 2, 3)
#define C4(f) SAY("-> %d\n", (int)f(6))
#define C5(f) SAY("-> %d\n", f(3, 4))
#define C6(f) f(1, 2, 3, 4, 5)
#define C7(f) f(7)
#define C8(f) SAY("-> %s\n", (char *)f(2))
#define C9(f) SAY("-> %d\n", f(200) & 255)
#define C10(f) f(-7)
#define C11(f) SAY("-> %d\n", f(12))
#define C12(f) SAY("-> %d\n", f(1, -2LL))
#define C13(f) SAY("-> %d\n", f(0x700000009LL))
#define C14(f) SAY("-> %g\n", f(3.5f))
#define C15(f) f(1.1f)
#define C16(f) f(1.1)
#define C17(f) SAY("-> %d\n", f(2.5f, 'c', -3))
#define C18(f) SAY("-> %g\n", f(4, 9))
#define C19(f) SAY("-> %g\n", f(4))
#define C20(f) f((int)"abc")
#define C21(f) SAY("-> %d\n", f(plus, 5))
#define C22(f) f(-1, "s", 0.125, &number)

int main (void) {
  int number = 5; pthread_t id; struct sigaction action;
  BOTH(f_nothing, int (*volatile p)(int, int), C1);
  BOTH(f_none, void (*volatile p)(int), C2);
  BOTH(f_one, void (*volatile p)(int, int, int), C3);
  BOTH(f_first, long long (*volatile p)(int), C4);
  BOTH(f_two, int (*volatile p)(), C5);
  BOTH(f_five, void (*volatile p)(), C6);
  BOTH(f_void, int (*volatile p)(int), C7);
  BOTH(f_name, int (*volatile p)(int), C8);
  BOTH(f_byte, int (*volatile p)(), C9);
  BOTH(f_short, int (*volatile p)(), C10);
  BOTH(f_wide, void (*volatile p)(int), C10);
  BOTH(f_wide_last, int (*volatile p)(), C12);
  BOTH(f_long, int (*volatile p)(long long), C13);
  BOTH(f_double, double (*volatile p)(), C14);
  BOTH(f_half, float (*volatile p)(float), C15);
  BOTH(f_float, double (*volatile p)(double), C16);
  BOTH(f_old, int (*volatile p)(), C17);
  BOTH(f_result, float (*volatile p)(int, int), C18);
  BOTH(f_small, double (*volatile p)(int), C19);
  BOTH(f_text, void (*volatile p)(int), C20);
  BOTH(f_call, int (*volatile p)(), C21);
  BOTH(f_weak, int (*volatile p)(), C5);
  BOTH(f_strict, void (*volatile p)(), C22);
  SAY("number %d\n", number);

  // One function given different arguments in one file.
  f_five(1, 2, 3, 4, 5); f_two(1, 2); f_two(1, 2, 3); f_five(5, 4, 3, 2, 1, 0); f_two(3, 4LL);
  f_more(1); f_more(2, 3); f_more(3, 4, 5LL, 6.0);
  SAY("same place %d\n", f_where() == (void *)f_two);
  // Inside one file.
  inside(1, 2); inside(3, 4, 5); ((void (*)(int, int, int))plus)(1, 2, 3); SAY("cast %d\n", ((int (*)(long long))plus)(0x100000001LL));
  // A function with `...` that the file does not know for one.
  f_say("say\n"); f_say("%d %s\n", 1, "two"); f_say("%s %g %lld %c\n", "all", 2.5, 1LL << 40, 'x');
  SAY("sum %d %d\n", f_sum(0), f_sum(20, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20));
  SAY("mean %g\n", f_mean(3, 1.0, 2.0f, 6.0));
  f_pad(1, 2, 3, 4LL, 5.5, "six"); f_pad(1, 2, 3, -4LL, 5.5f, "seven", 8);
  for (int i = 0; i < 100000; i++) number = f_sum(3, i, 1, 1);
  SAY("many %d\n", number);
  // From a thread, from a handler, and left by a jump.
  pthread_create(&id, 0, thread, 0); pthread_join(id, 0);
  memset(&action, 0, sizeof action); action.sa_handler = handler; sigaction(SIGUSR1, &action, 0); raise(SIGUSR1);
  for (int i = 0; i < 3; i++) { int came = setjmp(back); if (came == 0) f_call(leap, i + 1, 0); else SAY("jumped %d\n", came); }
  return 0;
}
