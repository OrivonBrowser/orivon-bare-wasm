// covers: f:wcpcpy f:wcpncpy f:wcscasecmp f:wcscasecmp_l f:wcscat f:wcschr f:wcscmp f:wcscpy f:wcscspn f:wcsdup f:wcslen f:wcsncasecmp f:wcsncasecmp_l
// covers: f:wcsncat f:wcsncmp f:wcsncpy f:wcsnlen f:wcspbrk f:wcsrchr f:wcsspn f:wcsstr f:wcswcs f:wcstok f:wmemchr f:wmemcmp f:wmemcpy f:wmemmove f:wmemset
// covers: f:wcscoll f:wcscoll_l f:wcsxfrm f:wcsxfrm_l f:strcoll f:strcoll_l f:strxfrm f:strxfrm_l
#include <wchar.h>
#include <wctype.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <locale.h>
#include <errno.h>
#include <unistd.h>
#ifndef __wasm__
#include <sys/mman.h>
#endif
#ifdef __GLIBC__
extern wchar_t *wcswcs(const wchar_t *, const wchar_t *);
#endif

static wchar_t A[256], B[256], R[256];
static unsigned seed = 5;
static unsigned rnd(void) { seed = seed * 1103515245 + 12345; return seed >> 16; }
static int bad;
#define CHECK(x) do { if (!(x)) { if (bad++ < 12) printf("wrong: %s len=%d a=%d b=%d\n", #x, n, i, j); } } while (0)
static int sgn(long v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }
static const wchar_t alpha[] = { L'a', L'A', L'b', L'B', 0xe9, 0xc9, 0x3b1, 0x391, 0x4e00, 0x1f600, L'z', L'Z', 0x10ffff };
#define NA 13
static wchar_t fold(wchar_t c) { return c == L'A' ? L'a' : c == L'B' ? L'b' : c == L'Z' ? L'z' : c == 0xc9 ? 0xe9 : c == 0x391 ? 0x3b1 : c; }
static void str(wchar_t *buf, wchar_t *p, int n, int na) { for (int k = 0; k < 256; k++) buf[k] = alpha[rnd() % NA]; for (int k = 0; k < n; k++) p[k] = alpha[rnd() % na]; p[n] = 0; }
static int rcmp(const wchar_t *a, const wchar_t *b, size_t n, int f) {
	for (size_t k = 0; k < n; k++) { wchar_t x = a[k], y = b[k]; if (f) x = fold(x), y = fold(y); if (x != y) return (unsigned)x < (unsigned)y ? -1 : 1; if (!x) break; }
	return 0;
}
static size_t rlen(const wchar_t *s) { size_t k = 0; while (s[k]) k++; return k; }
static const wchar_t *rfind(const wchar_t *s, wchar_t c) { for (;; s++) { if (*s == c) return s; if (!*s) return 0; } }
static const wchar_t *rrfind(const wchar_t *s, wchar_t c) { const wchar_t *r = 0; for (;; s++) { if (*s == c) r = s; if (!*s) return r; } }
static const wchar_t *rsub(const wchar_t *h, const wchar_t *nd) { for (size_t m = rlen(nd);; h++) { if (!rcmp(h, nd, m, 0)) return h; if (!*h) return 0; } }
static wchar_t *edge(size_t count) {
#ifdef __wasm__
	size_t pages = __builtin_wasm_memory_grow(0, 1);
	return (wchar_t *)((pages + 1) * 65536) - count;
#else
	long page = sysconf(_SC_PAGESIZE);
	char *m = mmap(0, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	mprotect(m + page, page, PROT_NONE);
	return (wchar_t *)(m + page) - count;
#endif
}
int main(void) {
	setlocale(LC_ALL, "C.UTF-8");
	locale_t l = newlocale(LC_ALL_MASK, "C.UTF-8", 0);
	for (int n = 0; n <= 100; n++) for (int i = 0; i < 4; i++) {
		int j = (i + n) % 4;
		wchar_t *a = A + 16 + i, *b = B + 16 + j;
		str(A, a, n, NA);
		CHECK((wcslen)(a) == n); CHECK((wcsnlen)(a, n / 2) == n / 2); CHECK((wcsnlen)(a, n + 5) == n);
		str(B, b, 0, NA); memcpy(R, B, sizeof B); memcpy(R + 16 + j, a, (n + 1) * 4);
		CHECK((wcscpy)(b, a) == b); CHECK(!memcmp(B, R, sizeof B));
		str(B, b, 0, NA); memcpy(R, B, sizeof B); memcpy(R + 16 + j, a, (n + 1) * 4);
		CHECK((wcpcpy)(b, a) == b + n); CHECK(!memcmp(B, R, sizeof B));
		for (int m = 0; m <= n + 6; m += 1 + rnd() % 5) {
			int took = m < n ? m : n;
			str(B, b, 0, NA); memcpy(R, B, sizeof B); memcpy(R + 16 + j, a, took * 4); for (int k = took; k < m; k++) R[16 + j + k] = 0;
			CHECK((wcsncpy)(b, a, m) == b); CHECK(!memcmp(B, R, sizeof B));
			str(B, b, 0, NA); memcpy(R, B, sizeof B); memcpy(R + 16 + j, a, took * 4); for (int k = took; k < m; k++) R[16 + j + k] = 0;
			CHECK((wcpncpy)(b, a, m) == b + took); CHECK(!memcmp(B, R, sizeof B));
			int h = rnd() % 10;
			str(B, b, h, NA); memcpy(R, B, sizeof B); memcpy(R + 16 + j + h, a, took * 4); R[16 + j + h + took] = 0;
			CHECK((wcsncat)(b, a, m) == b); CHECK(!memcmp(B, R, sizeof B));
		}
		{ int h = rnd() % 10; str(B, b, h, NA); memcpy(R, B, sizeof B); memcpy(R + 16 + j + h, a, (n + 1) * 4); CHECK((wcscat)(b, a) == b); CHECK(!memcmp(B, R, sizeof B)); }
		{ wchar_t *d = (wcsdup)(a); CHECK(d != a && !rcmp(d, a, -1, 0)); free(d); }
		str(A, a, n, 1 + rnd() % NA);
		wchar_t c = rnd() % 4 ? a[n ? rnd() % n : 0] : alpha[rnd() % NA];
		CHECK((wcschr)(a, c) == rfind(a, c)); CHECK((wcsrchr)(a, c) == rrfind(a, c));
		str(B, b, rnd() % 4, NA);
		int in = 0, out = 0;
		while (a[in] && rrfind(b, a[in])) in++;
		while (a[out] && !rrfind(b, a[out])) out++;
		CHECK((wcsspn)(a, b) == in); CHECK((wcscspn)(a, b) == out); CHECK((wcspbrk)(a, b) == (a[out] ? a + out : 0));
		str(A, a, n, 3); str(B, b, rnd() % 5, 3);
		CHECK((wcsstr)(a, b) == rsub(a, b)); CHECK(wcswcs(a, b) == rsub(a, b));
		str(A, a, n, NA); str(B, b, n, NA); if (rnd() % 2) wcscpy(b, a); if (n && rnd() % 2) b[rnd() % n] = alpha[rnd() % NA]; if (n && rnd() % 2) b[rnd() % n] = towupper(b[rnd() % n]);
		CHECK(sgn((wcscmp)(a, b)) == rcmp(a, b, -1, 0));
		CHECK(sgn((wcscasecmp)(a, b)) == rcmp(a, b, -1, 1)); CHECK(sgn((wcscasecmp_l)(a, b, l)) == rcmp(a, b, -1, 1));
		for (int m = 0; m <= n + 2; m += 1 + rnd() % 4) {
			CHECK(sgn((wcsncmp)(a, b, m)) == rcmp(a, b, m, 0));
			CHECK(sgn((wcsncasecmp)(a, b, m)) == rcmp(a, b, m, 1)); CHECK(sgn((wcsncasecmp_l)(a, b, m, l)) == rcmp(a, b, m, 1));
		}
		/* wmem: zeros are ordinary values */
		for (int k = 0; k < 256; k++) A[k] = rnd() % 3 ? alpha[rnd() % NA] : 0, B[k] = alpha[rnd() % NA];
		memcpy(R, B, sizeof B); memcpy(R + 16 + j, a, n * 4);
		CHECK((wmemcpy)(b, a, n) == b); CHECK(!memcmp(B, R, sizeof B));
		for (int d = -5; d <= 5; d++) {
			for (int k = 0; k < 256; k++) B[k] = rnd(); memcpy(R, B, sizeof B);
			wchar_t t[128]; for (int k = 0; k < n; k++) t[k] = R[20 + k]; for (int k = 0; k < n; k++) R[20 + d + k] = t[k];
			CHECK((wmemmove)(B + 20 + d, B + 20, n) == B + 20 + d); CHECK(!memcmp(B, R, sizeof B));
		}
		memcpy(R, B, sizeof B); for (int k = 0; k < n; k++) R[16 + j + k] = 0x1f600;
		CHECK((wmemset)(b, 0x1f600, n) == b); CHECK(!memcmp(B, R, sizeof B));
		c = rnd() % 3 ? A[16 + i + (n ? rnd() % n : 0)] : 0;
		int first = -1; for (int k = 0; k < n && first < 0; k++) if (a[k] == c) first = k;
		CHECK((wmemchr)(a, c, n) == (first < 0 ? 0 : a + first));
		memcpy(b, a, n * 4); if (n && rnd() % 2) b[rnd() % n] ^= 1;
		int r = 0; for (int k = 0; k < n && !r; k++) r = a[k] < b[k] ? -1 : a[k] > b[k];
		CHECK(sgn((wmemcmp)(a, b, n)) == r);
	}
	printf("wide strings: %d wrong\n", bad); bad = 0;
	for (int n = 0; n <= 40; n++) {
		int i = 0, j = 0;
		wchar_t *e = edge(n + 1);
		for (int k = 0; k < n; k++) e[k] = L'a' + k % 23; e[n] = 0;
		CHECK((wcslen)(e) == n); CHECK((wcsnlen)(e, 99) == n); CHECK((wcschr)(e, L'Z') == 0); CHECK((wcsrchr)(e, 0) == e + n); CHECK((wcscmp)(e, e) == 0); CHECK((wcsncmp)(e, e, 99) == 0);
		CHECK((wcsstr)(e, L"zZ") == 0); CHECK((wcsspn)(e, e) == n); CHECK((wcscpy)(A, e) == A); CHECK((wcscasecmp)(e, A) == 0);
		e = edge(n); wmemset(e, L'q', n); CHECK((wcsnlen)(e, n) == n); CHECK((wmemchr)(e, L'Z', n) == 0); CHECK((wmemcmp)(e, e, n) == 0); (wmemcpy)(A, e, n); (wcsncpy)(A, e, n); CHECK((wcsncmp)(e, A, n) == 0);
	}
	printf("at the end of memory: %d wrong\n", bad); bad = 0;
	{ wchar_t s[] = L"  a, b,,c  ", *save, *p; printf("wcstok:"); for (p = wcstok(s, L" ,", &save); p; p = wcstok(0, L" ,", &save)) printf(" <%ls>", p); printf(" again=%d\n", wcstok(0, L" ,", &save) != 0);
		wchar_t t[] = L"\x3b1|\x3b2", u[] = L""; p = wcstok(t, L"|", &save); printf("<%ls>", p); p = wcstok(0, L"|", &save); printf(" <%ls>", p); printf(" %d\n", wcstok(u, L"|", &save) != 0); }
	/* collation in C and C.UTF-8 is the order of the code points, and transforming agrees with it */
	static const char *w[] = { "", "a", "A", "aa", "ab", "b", "B", "a b", "a-b", "\xc3\xa9", "e", "f", "\xc3\x89", "z", "\xce\xb1", "\xe4\xb8\x80", "\xf0\x9f\x98\x80", "10", "9" };
	const char *locs[] = { "C", "C.UTF-8" };
	for (int g = 0; g < 2; g++) {
		setlocale(LC_ALL, locs[g]);
		locale_t cl = newlocale(LC_ALL_MASK, locs[g], 0);
		for (int i = 0; i < 19; i++) {
			printf("%s coll %2d ", locs[g], i);
			for (int j = 0; j < 19; j++) {
				int n = 0;
				int a = sgn(strcoll(w[i], w[j]));
				CHECK(sgn(strcoll_l(w[i], w[j], cl)) == a);
				char x[64], y[64]; CHECK(strxfrm(x, w[i], 64) < 64); strxfrm(y, w[j], 64); CHECK(sgn(strcmp(x, y)) == a);
				CHECK(strxfrm_l(x, w[i], 64, cl) == strxfrm(0, w[i], 0)); strxfrm_l(y, w[j], 64, cl); CHECK(sgn(strcmp(x, y)) == a);
				putchar(a < 0 ? '<' : a > 0 ? '>' : '=');
				if (g) {
					wchar_t p[32], q[32], X[64], Y[64]; mbstowcs(p, w[i], 32); mbstowcs(q, w[j], 32);
					int b = sgn(wcscoll(p, q));
					CHECK(b == a); CHECK(sgn(wcscoll_l(p, q, cl)) == b);
					CHECK(wcsxfrm(X, p, 64) < 64); wcsxfrm(Y, q, 64); CHECK(sgn(wcscmp(X, Y)) == b);
					CHECK(wcsxfrm_l(X, p, 64, cl) == wcsxfrm(0, p, 0)); wcsxfrm_l(Y, q, 64, cl); CHECK(sgn(wcscmp(X, Y)) == b);
				}
			}
			printf("\n");
		}
		freelocale(cl);
	}
	{ int n = 0, i = 0, j = 0; char x[4] = "###"; size_t r = strxfrm(x, "abcdef", 3); CHECK(r >= 3); CHECK(x[3] == 0);
		wchar_t X[4] = { 1, 1, 1, 9 }; CHECK(wcsxfrm(X, L"abcdef", 3) >= 3); CHECK(X[3] == 9); }
	printf("collation: %d wrong\n", bad);
	return 0;
}
