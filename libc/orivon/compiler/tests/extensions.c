// build: eh
// flags: -O2
// native: -latomic
// covers: h:alloca.h f:longjmp
// What gcc and clang add to C and programs written for Linux lean on: labels as values, sections walked by __start_ and __stop_, weak
// names and aliases, constructors by priority, cleanup, variable arrays, alloca in a loop, overflow and bit builtins, reads that are
// not aligned, asm that only orders, atomics of a structure, tentative setjmp values.
#include <alloca.h>
#include <limits.h>
#include <setjmp.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define N __attribute__((noinline))
static char order[32]; static int at;
__attribute__((constructor)) static void last(void) { order[at++] = 'c'; }
__attribute__((constructor(300))) static void second(void) { order[at++] = 'b'; }
__attribute__((constructor(101))) static void first(void) { order[at++] = 'a'; }
__attribute__((destructor(101))) static void leave_last(void) { puts("destructor 101"); }
__attribute__((destructor(300))) static void leave_second(void) { puts("destructor 300"); }
__attribute__((destructor)) static void leave_first(void) { puts("destructor"); }
struct entry { const char *name; int size; };
#define ENTRY(x) static const struct entry entry_##x __attribute__((used, section("entries"))) = {#x, sizeof #x}
ENTRY(one); ENTRY(three); ENTRY(fourteen);
extern const struct entry __start_entries[], __stop_entries[];
N int real(int a) { return a + 1; }
int alias(int) __attribute__((alias("real"))); int weak_alias(int) __attribute__((weak, alias("real")));
extern int missing(int) __attribute__((weak)); extern int missing_datum __attribute__((weak));
int datum = 4; extern int datum_alias __attribute__((alias("datum")));
N static int threaded(const unsigned char *p) {
	static const void *const table[] = {&&add, &&twice, &&again, &&end};
	static const int apart[] = {&&add - &&add, &&twice - &&add, &&again - &&add, &&end - &&add};
	int a = 0, n = 0; goto *table[*p++];
add: a++; goto *(&&add + apart[*p++]);
twice: a *= 2; goto *table[*p++];
again: if (n++ < 3) p -= 3; goto *table[*p++];
end: return a;
}
static void done(int *p) { printf("done %d\n", *p); }
N static int variable(int n) { int a[n][n + 1]; for (int i = 0; i < n; i++) for (int j = 0; j <= n; j++) a[i][j] = i * j; int s = 0; for (int i = 0; i < n; i++) s += a[i][n]; return s + (int)(sizeof a / sizeof a[0][0]); }
N static int blocks(int n) { int s = 0; char *before = NULL; for (int i = 0; i < n; i++) { char *p = alloca(1000); memset(p, i, 1000); s += p[999] + (before ? before[0] : 0); before = p; } return s; }
N static int first_of(const char *s, ...) { __builtin_va_list l, m; __builtin_va_start(l, s); __builtin_va_copy(m, l); int a = __builtin_va_arg(l, int); long long b = __builtin_va_arg(l, long long); double d = __builtin_va_arg(m, int); __builtin_va_end(l); __builtin_va_end(m); return a + (int)(b >> 33) + (int)d; }
struct pointer_and_count { void *pointer; unsigned count; }; struct wide { long long a, b; };
static jmp_buf back;
int main(int argc, char **argv) {
	(void)argv;
	printf("order %s\n", order);
	// gcc lays statics out backwards, clang in order.
	int n = 0, sizes = 0; for (const struct entry *e = __start_entries; e < __stop_entries; e++) n++, sizes += e->size + e->name[0]; printf("%d entries, %d\n", n, sizes);
	datum = 9; printf("weak %d %d %d %d %d\n", alias(1), weak_alias(2), missing != 0, &missing_datum != 0, datum_alias);
	printf("labels %d %d\n", threaded((unsigned char[]){0, 0, 1, 2, 3}), threaded((unsigned char[]){0, 1, 1, 0, 3}));
	{ int x __attribute__((cleanup(done))) = 3; x += argc; }
	for (int i = 0; i < 3; i++) { int y __attribute__((cleanup(done))) = i; if (i == 1) break; }
	printf("arrays %d %d %d\n", variable(6), blocks(500), first_of("", 5, 3LL << 33));
	switch (argc + 4) { case 1 ... 9: puts("range"); }
	volatile unsigned x = 0x00f0c001u; volatile unsigned long long y = 0xff00ff0012345678ull; int o; unsigned u; long long l;
	printf("bits %d %d %d %d %d %d %d\n", __builtin_clz(x), __builtin_ctz(x), __builtin_popcount(x), __builtin_ffs(x), __builtin_parity(x), __builtin_clzll(y), __builtin_clrsb(x));
	printf("swap %x %llx %x\n", __builtin_bswap32(x), __builtin_bswap64(y), __builtin_bswap16(x));
	int over = __builtin_add_overflow(INT_MAX, argc, &o), far = __builtin_mul_overflow(x, x, &u), wide = __builtin_mul_overflow((long long)y, 300ll, &l);
	printf("overflow %d %d, %d %u, %d %lld\n", over, o, far, u, wide, l);
	unsigned char raw[24]; for (int i = 0; i < 24; i++) raw[i] = i * 17; volatile int off = argc; unsigned a4; unsigned long long a8; double ad;
	a4 = *(unsigned *)(raw + off), a8 = *(unsigned long long *)(raw + off + 2), ad = *(double *)(raw + off + 4); printf("unaligned %x %llx %g\n", a4, a8, ad);
	__asm__ volatile("" ::: "memory"); int r = argc; __asm__("" : "+r"(r)); printf("asm %d\n", r);
	_Alignas(64) char aligned[3]; printf("aligned %d\n", (int)((uintptr_t)aligned % 64));
	_Atomic struct pointer_and_count s; atomic_init(&s, ((struct pointer_and_count){0, 1})); struct pointer_and_count e = atomic_load(&s), next = {&e, 2};
	int swapped = atomic_compare_exchange_strong(&s, &e, next); struct pointer_and_count now = atomic_load(&s);
	_Atomic double d = 1.5; d += 2; _Atomic char c = 127; c++; _Atomic long long q = 1LL << 40; q ^= 5; atomic_bool b = argc; printf("atomic %d %u %g %d %lld %d %s\n", swapped, now.count, (double)d, c, (long long)q, b, "end");
	volatile int turns = 0; int got = setjmp(back); if (turns++ < 3) longjmp(back, turns - 1); printf("setjmp %d %d\n", turns, got);
	union { float f; unsigned u; } pun = {.f = 1.5f}; printf("pun %x\n", pun.u);
	return 7;
}
