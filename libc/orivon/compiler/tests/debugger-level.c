// build: eh
// flags: -Og -g
// -Og, the level gcc has for a debugger and many projects use for their tests: a program built with it is valid and right.
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
struct pair { long long a; double b; };
static jmp_buf again;
static int sum(int n, ...) { va_list l; int s = 0; va_start(l, n); for (int i = 0; i < n; i++) { int one = va_arg(l, int); s += one; } va_end(l); return s; }
static struct pair twice(struct pair p) { struct pair q = p; q.a *= 2, q.b *= 2; return q; }
static float narrow(double d, unsigned char c) { float f = (float)d; unsigned char k = c; return f * k; }
static int leave(int depth, int *kept) { int here = depth * 3; if (depth == 0) longjmp(again, 5); *kept += here; return leave(depth - 1, kept) + here; }
static int choose(const char *word) {
	size_t n = strlen(word); int unused = 9;
	switch (n) { case 0: return -1; case 3: { int inner = word[1]; return inner; } default: for (size_t i = 0; i < n; i++) { char c = word[i]; if (c == 'x') return (int)i; } }
	return unused;
}
int main(int argc, char **argv) {
	int volatile kept_out = 1; static int kept; struct pair p = {3, 1.25}; p = twice(p);
	printf("%d %d %lld %g %g\n", argc, sum(4, 1, 2, 3, 4), p.a, p.b, narrow(1.5, 3));
	int got = setjmp(again); if (got == 0) { kept_out = 7; leave(4, &kept); }
	printf("left with %d, %d, %d\n", got, kept_out, kept);
	printf("%d %d %d %d\n", choose(""), choose("abc"), choose("matrix"), choose("word"));
	return argv[argc] != NULL;
}
