// covers: f:index f:rindex f:stpcpy f:stpncpy f:strcat f:strchr f:strchrnul f:strcmp f:strcpy f:strcspn f:strdup f:strlcat f:strlcpy f:strlen
// covers: f:strncat f:strncmp f:strncpy f:strndup f:strnlen f:strpbrk f:strrchr f:strspn f:strstr f:strcasecmp f:strcasecmp_l f:strcasestr
// covers: f:strncasecmp f:strncasecmp_l
// Every length 0 to 130 at every start of 0 to 15, against the plainest code that can be right, then strings that end where memory ends.
// limit: 120
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <locale.h>
#include <errno.h>
#include <unistd.h>
#ifndef __wasm__
#include <sys/mman.h>
#endif

static char A[512], B[512], R[512];
static unsigned seed = 11;
static unsigned rnd(void) { seed = seed * 1103515245 + 12345; return seed >> 16; }
static int bad;
#define CHECK(x) do { if (!(x)) { if (bad++ < 12) printf("wrong: %s len=%d a=%d b=%d\n", #x, n, i, j); } } while (0)
static int sgn(int v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }
static int low(unsigned char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static size_t rlen(const char *s) { size_t k = 0; while (s[k]) k++; return k; }
static int rcmp(const char *a, const char *b, size_t n, int fold) {
	for (size_t k = 0; k < n; k++) {
		int x = (unsigned char)a[k], y = (unsigned char)b[k];
		if (fold) x = low(x), y = low(y);
		if (x != y) return x < y ? -1 : 1;
		if (!x) break;
	}
	return 0;
}
static const char *rfind(const char *s, int c) { for (;; s++) { if ((unsigned char)*s == (unsigned char)c) return s; if (!*s) return 0; } }
static const char *rrfind(const char *s, int c) { const char *r = 0; for (;; s++) { if ((unsigned char)*s == (unsigned char)c) r = s; if (!*s) return r; } }
static const char *rsub(const char *h, const char *nd, int fold) {
	for (size_t m = rlen(nd);; h++) { if (!rcmp(h, nd, m, fold)) return h; if (!*h) return 0; }
}
/* A string of n letters with nothing after it that a reader may lean on. */
static void str(char *buf, char *p, int n, int alpha) {
	for (int k = 0; k < 512; k++) buf[k] = 1 + rnd() % 255;
	for (int k = 0; k < n; k++) p[k] = alpha ? "aAbB\xe9\x80zZ-"[rnd() % alpha] : 1 + rnd() % 255;
	p[n] = 0;
}
static char *edge(size_t size) {
#ifdef __wasm__
	size_t pages = __builtin_wasm_memory_grow(0, 1);
	return (char *)((pages + 1) * 65536 - size);
#else
	long page = sysconf(_SC_PAGESIZE);
	char *m = mmap(0, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	mprotect(m + page, page, PROT_NONE);
	return m + page - size;
#endif
}

int main(void) {
	locale_t cl = newlocale(LC_ALL_MASK, "C.UTF-8", 0);
	for (int n = 0; n <= 130; n++) for (int i = 0; i < 16; i++) {
		int j = (i * 5 + n) % 16;
		char *a = A + 64 + i, *b = B + 64 + j;
		str(A, a, n, 0);
		CHECK((strlen)(a) == n);
		for (int m = n > 3 ? n - 3 : 0; m <= n + 3; m++) CHECK((strnlen)(a, m) == (m < n ? m : n));
		CHECK((strnlen)(a, (size_t)-1) == n);
		str(B, b, rnd() % 20, 0); memcpy(R, B, 512); memcpy(R + 64 + j, a, n + 1);
		CHECK((strcpy)(b, a) == b); CHECK(!memcmp(B, R, 512));
		str(B, b, 0, 0); memcpy(R, B, 512); memcpy(R + 64 + j, a, n + 1);
		CHECK((stpcpy)(b, a) == b + n); CHECK(!memcmp(B, R, 512));
		for (int m = 0; m <= n + 9; m += 1 + rnd() % 5) {
			int took = m < n ? m : n;
			str(B, b, 0, 0); memcpy(R, B, 512);
			memcpy(R + 64 + j, a, took); memset(R + 64 + j + took, 0, m - took);
			CHECK((strncpy)(b, a, m) == b); CHECK(!memcmp(B, R, 512));
			str(B, b, 0, 0); memcpy(R, B, 512);
			memcpy(R + 64 + j, a, took); memset(R + 64 + j + took, 0, m - took);
			CHECK((stpncpy)(b, a, m) == b + took); CHECK(!memcmp(B, R, 512));
			int h = rnd() % 20;
			str(B, b, h, 0); memcpy(R, B, 512); memcpy(R + 64 + j + h, a, took); R[64 + j + h + took] = 0;
			CHECK((strncat)(b, a, m) == b); CHECK(!memcmp(B, R, 512));
			/* strlcpy and strlcat: m is the room. */
			str(B, b, h, 0); memcpy(R, B, 512);
			if (m) { int t = n < m - 1 ? n : m - 1; memcpy(R + 64 + j, a, t); R[64 + j + t] = 0; }
			CHECK((strlcpy)(b, a, m) == n); CHECK(!memcmp(B, R, 512));
			str(B, b, h, 0); memcpy(R, B, 512);
			size_t ret = (m <= h ? m : h) + n;
			if (m > h) { int t = n < m - h - 1 ? n : m - h - 1; memcpy(R + 64 + j + h, a, t); R[64 + j + h + t] = 0; }
			CHECK((strlcat)(b, a, m) == ret); CHECK(!memcmp(B, R, 512));
			char *d = (strndup)(a, m); CHECK(rlen(d) == took && !memcmp(d, a, took)); free(d);
		}
		{ int h = rnd() % 30; str(B, b, h, 0); memcpy(R, B, 512); memcpy(R + 64 + j + h, a, n + 1); CHECK((strcat)(b, a) == b); CHECK(!memcmp(B, R, 512)); }
		{ char *d = (strdup)(a); CHECK(d != a && !strcmp(d, a)); free(d); }

		str(A, a, n, 9);
		int c = rnd() % 4 ? (unsigned char)a[n ? rnd() % n : 0] : (int)(rnd() % 256);
		CHECK((strchr)(a, c + 256) == rfind(a, c)); CHECK((strrchr)(a, c - 256) == rrfind(a, c));
		CHECK((index)(a, c) == rfind(a, c)); CHECK((rindex)(a, c) == rrfind(a, c));
		CHECK((strchrnul)(a, c) == (rfind(a, c) ? rfind(a, c) : a + n));
		str(B, b, rnd() % 5, 9);
		int in = 0, out = 0;
		while (a[in] && rrfind(b, a[in])) in++;
		while (a[out] && !rrfind(b, a[out])) out++;
		CHECK((strspn)(a, b) == in); CHECK((strcspn)(a, b) == out); CHECK((strpbrk)(a, b) == (a[out] ? a + out : 0));
		str(B, b, n, 9); if (rnd() % 2) strcpy(b, a); if (n && rnd() % 2) b[rnd() % n] ^= 32 >> (rnd() % 2) * 5;
		if (rnd() % 4 == 0 && n) b[rnd() % n] = 0;
		CHECK(sgn((strcmp)(a, b)) == rcmp(a, b, (size_t)-1, 0));
		CHECK(sgn((strcasecmp)(a, b)) == rcmp(a, b, (size_t)-1, 1));
		CHECK(sgn((strcasecmp_l)(a, b, cl)) == rcmp(a, b, (size_t)-1, 1));
		for (int m = 0; m <= n + 2; m += 1 + rnd() % 4) {
			CHECK(sgn((strncmp)(a, b, m)) == rcmp(a, b, m, 0));
			CHECK(sgn((strncasecmp)(a, b, m)) == rcmp(a, b, m, 1));
			CHECK(sgn((strncasecmp_l)(a, b, m, cl)) == rcmp(a, b, m, 1));
		}
	}
	printf("strings: %d wrong\n", bad); bad = 0;
	for (int r = 0; r < 40000; r++) {
		int n = rnd() % 130, m = rnd() % 40, i = rnd() % 16, j = m, alpha = 1 + rnd() % 4;
		char *a = A + 64 + i, *b = B + 64;
		str(A, a, n, alpha); str(B, b, m, alpha);
		if (m <= n && rnd() % 2) { memcpy(b, a + rnd() % (n - m + 1), m); if (rnd() % 2) for (int k = 0; k < m; k++) if ((b[k] | 32) >= 'a' && (b[k] | 32) <= 'z') b[k] ^= 32; }
		CHECK((strstr)(a, b) == rsub(a, b, 0));
		CHECK((strcasestr)(a, b) == rsub(a, b, 1));
	}
	printf("substrings: %d wrong\n", bad); bad = 0;
	{ int n = 0, i = 0, j = 0, big = 1 << 20;
		char *h = malloc(big + 1), *nd = malloc(5001);
		memset(h, 'a', big); h[big] = 0; memset(nd, 'a', 5000); nd[4999] = 'b'; nd[5000] = 0;
		CHECK((strstr)(h, nd) == 0); CHECK((strcasestr)(h, nd + 4900) == 0);
		h[big - 1] = 'b';
		CHECK((strstr)(h, nd) == h + big - 5000); CHECK((strcasestr)(h, nd + 4900) == h + big - 100);
		CHECK((strlen)(h) == big); CHECK((strchr)(h, 'b') == h + big - 1); CHECK((strspn)(h, "a") == big - 1);
		printf("a megabyte: %d wrong\n", bad); bad = 0; free(h); free(nd); }
	for (int n = 0; n <= 70; n++) {
		int i = 0, j = 0;
		char *e = edge(n + 1);
		for (int k = 0; k < n; k++) e[k] = 'a' + k % 23;
		e[n] = 0;
		CHECK((strlen)(e) == n); CHECK((strnlen)(e, 200) == n); CHECK((strchr)(e, 'Z') == 0); CHECK((strrchr)(e, 0) == e + n);
		CHECK((strchrnul)(e, 'Z') == e + n); CHECK((strcmp)(e, e) == 0); CHECK((strncmp)(e, e, 500) == 0); CHECK((strcasecmp)(e, e) == 0); CHECK((strncasecmp)(e, e, 500) == 0);
		CHECK((strcpy)(A, e) == A && !strcmp(A, e)); CHECK((stpcpy)(A, e) == A + n); CHECK((strncpy)(A, e, 100) == A); CHECK((strspn)(e, e) == n);
		CHECK((strcspn)(e, "ZY") == n); CHECK((strpbrk)(e, "ZY") == 0); CHECK((strstr)(e, "zZ") == 0); CHECK((strcasestr)(e, "zZ") == 0);
		CHECK((strlcpy)(A, e, 100) == n); A[0] = 0; CHECK((strlcat)(A, e, 100) == n); A[0] = 0; CHECK((strcat)(A, e) == A); A[0] = 0; CHECK((strncat)(A, e, 100) == A);
		char *d = (strdup)(e); CHECK(!strcmp(d, e)); free(d); d = (strndup)(e, 100); CHECK(!strcmp(d, e)); free(d);
		/* no terminator at all, bounded calls only */
		e = edge(n); memset(e, 'q', n);
		CHECK((strnlen)(e, n) == n); d = (strndup)(e, n); CHECK(rlen(d) == n); free(d);
		CHECK((strncmp)(e, e, n) == 0); CHECK((strncasecmp)(e, e, n) == 0);
		A[0] = 0; (strncat)(A, e, n); CHECK(rlen(A) == n); (strncpy)(A, e, n); CHECK(!memcmp(A, e, n));
	}
	printf("at the end of memory: %d wrong\n", bad);
	return 0;
}
