// build: eh
// flags: -O2
// covers: f:signal f:setitimer o:SIGALRM f:longjmp
// limit: 90
// A handler that runs while a function computes leaves that function's own variables alone. One that calls nothing keeps its small arrays
// below the stack pointer without moving it, where a handler's frames must not begin. Then a longjmp out of many blocks of alloca gives
// the stack back.
#include <alloca.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#define N __attribute__((noinline))
static volatile sig_atomic_t hits, sink;
static void handler(int s) { char b[300]; memset(b, 0xee, sizeof b); snprintf(b, sizeof b, "%d %s", s, "writes its own frame"); sink += b[3]; hits++; }
N static unsigned words(unsigned n, unsigned seed) {
	volatile unsigned t[16]; unsigned bad = 0; for (int i = 0; i < 16; i++) t[i] = i * seed;
	for (unsigned i = 0; i < n; i++) t[i & 15] += 16, t[(i + 3) & 15] ^= 0;
	for (int i = 0; i < 16; i++) bad += t[i] != i * seed + n; return bad;
}
N static unsigned bytes(unsigned n) {
	volatile unsigned char t[100]; for (int i = 0; i < 100; i++) t[i] = i; unsigned bad = 0;
	for (unsigned i = 0; i < n; i++) { unsigned char a = t[i % 100]; t[i % 100] = t[99 - i % 100]; t[99 - i % 100] = a; }
	for (int i = 0; i < 100; i++) bad += t[i] != i && t[i] != 99 - i; return bad;
}
N static double few(unsigned n) { volatile double sum = 0, one = 1; for (unsigned i = 0; i < n; i++) sum = sum + one; return sum; }
static sigjmp_buf out; static void leave(int s) { siglongjmp(out, s); }
N static unsigned left_in_loop(void) { volatile unsigned k = 0; for (;;) k++; return k; }
static jmp_buf back;
N static int blocks(int n) {
	volatile int turns = 0, sum = 0; if (setjmp(back)) turns++;
	if (turns < n) { char *p = alloca(5000 + turns % 7); p[0] = 1, p[4999] = 1; sum += p[0] + p[4999]; longjmp(back, 1); }
	return sum;
}
int main(void) {
	struct itimerval fast = {{0, 2000}, {0, 2000}}, once = {{0, 0}, {0, 20000}}, off = {{0}}; unsigned bad[3] = {0};
	signal(SIGALRM, handler); setitimer(ITIMER_REAL, &fast, NULL);
	while (hits < 60) bad[0] += words(8000000, 7);
	while (hits < 120) bad[1] += bytes(4000000);
	while (hits < 180) bad[2] += few(4000000) != 4000000;
	setitimer(ITIMER_REAL, &off, NULL); printf("changed: words %u, bytes %u, doubles %u\n", bad[0], bad[1], bad[2]);
	signal(SIGALRM, leave); volatile int left = 0;
	if (sigsetjmp(out, 1)) left++;
	if (left < 20) { setitimer(ITIMER_REAL, &once, NULL); left_in_loop(); }
	signal(SIGALRM, SIG_IGN); printf("left a loop %d times\n", left);
	printf("blocks %d\n", blocks(20000));
	return 0;
}
