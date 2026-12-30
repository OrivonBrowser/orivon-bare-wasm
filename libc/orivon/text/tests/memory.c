// covers: f:memccpy f:memchr f:memcmp f:memcpy f:memmem f:memmove f:mempcpy f:memrchr f:memset f:bcmp f:bcopy f:bzero f:explicit_bzero f:swab f:ffs f:ffsl f:ffsll
// Every length 0 to 130 at every start of 0 to 15, against the plainest code that can be right, then strings that end where memory ends.
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
#ifndef __wasm__
#include <sys/mman.h>
#endif

static unsigned char A[512], B[512], R[512];
static unsigned seed = 7;
static unsigned rnd(void) { seed = seed * 1103515245 + 12345; return seed >> 16; }
static int bad;
#define CHECK(x) do { if (!(x)) { if (bad++ < 12) printf("wrong: %s len=%d a=%d b=%d\n", #x, n, i, j); } } while (0)
static int sgn(int v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }
static int rcmp(const unsigned char *a, const unsigned char *b, int n) { for (int k = 0; k < n; k++) if (a[k] != b[k]) return a[k] < b[k] ? -1 : 1; return 0; }
static void fill(unsigned char *p, int alpha) { for (int k = 0; k < 512; k++) p[k] = alpha ? rnd() % alpha : rnd(); }

/* The last `size` bytes before something that may not be read. */
static unsigned char *edge(size_t size) {
#ifdef __wasm__
	size_t pages = __builtin_wasm_memory_grow(0, 1);
	return (unsigned char *)((pages + 1) * 65536 - size);
#else
	long page = sysconf(_SC_PAGESIZE);
	unsigned char *m = mmap(0, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	mprotect(m + page, page, PROT_NONE);
	return m + page - size;
#endif
}

int main(void) {
	for (int n = 0; n <= 130; n++) for (int i = 0; i < 16; i++) {
		int j = (i * 7 + n) % 16;
		fill(A, 0); fill(B, 0); memcpy(R, B, 512);
		for (int k = 0; k < n; k++) R[64 + j + k] = A[64 + i + k];
		CHECK((memcpy)(B + 64 + j, A + 64 + i, n) == B + 64 + j); CHECK(!rcmp(B, R, 512));
		fill(B, 0); memcpy(R, B, 512);
		for (int k = 0; k < n; k++) R[64 + j + k] = A[64 + i + k];
		CHECK((mempcpy)(B + 64 + j, A + 64 + i, n) == B + 64 + j + n); CHECK(!rcmp(B, R, 512));
		fill(B, 0); memcpy(R, B, 512);
		(bcopy)(A + 64 + i, B + 64 + j, n);
		for (int k = 0; k < n; k++) R[64 + j + k] = A[64 + i + k];
		CHECK(!rcmp(B, R, 512));
		/* overlapping both ways */
		for (int d = -17; d <= 17; d++) {
			fill(B, 0); memcpy(R, B, 512);
			unsigned char t[256];
			for (int k = 0; k < n; k++) t[k] = R[100 + i + k];
			for (int k = 0; k < n; k++) R[100 + i + d + k] = t[k];
			CHECK((memmove)(B + 100 + i + d, B + 100 + i, n) == B + 100 + i + d); CHECK(!rcmp(B, R, 512));
		}
		fill(B, 0); memcpy(R, B, 512);
		for (int k = 0; k < n; k++) R[64 + i + k] = 0x7f;
		CHECK((memset)(B + 64 + i, 0x17f, n) == B + 64 + i); CHECK(!rcmp(B, R, 512));
		for (int k = 0; k < n; k++) R[64 + i + k] = 0;
		(bzero)(B + 64 + i, n); CHECK(!rcmp(B, R, 512));
		fill(B, 0); memcpy(R, B, 512);
		for (int k = 0; k < n; k++) R[64 + i + k] = 0;
		(explicit_bzero)(B + 64 + i, n); CHECK(!rcmp(B, R, 512));

		fill(A, 4); memcpy(B, A, 512);
		if (n && rnd() % 2) B[64 + j + rnd() % n] += 1 + rnd() % 200;
		memmove(B + 64 + j, B + 64 + j, n);
		for (int k = 0; k < n; k++) R[k] = B[64 + j + k];
		memmove(A + 64 + i, B + 64 + j, n);
		if (n) A[64 + i + rnd() % n] ^= (rnd() % 2) << 7;
		CHECK(sgn((memcmp)(A + 64 + i, B + 64 + j, n)) == rcmp(A + 64 + i, B + 64 + j, n));
		CHECK(((bcmp)(A + 64 + i, B + 64 + j, n) != 0) == (rcmp(A + 64 + i, B + 64 + j, n) != 0));

		fill(A, 0);
		int c = rnd() % 3 ? A[64 + i + (n ? rnd() % n : 0)] : (int)(rnd() % 256);
		int first = -1, last = -1;
		for (int k = 0; k < n; k++) if (A[64 + i + k] == c) { if (first < 0) first = k; last = k; }
		unsigned char *p = (memchr)(A + 64 + i, c + 256, n), *q = (memrchr)(A + 64 + i, c + 512, n);
		CHECK(p == (first < 0 ? 0 : A + 64 + i + first)); CHECK(q == (last < 0 ? 0 : A + 64 + i + last));
		fill(B, 0); memcpy(R, B, 512);
		int copy = first < 0 ? n : first + 1;
		for (int k = 0; k < copy; k++) R[64 + j + k] = A[64 + i + k];
		p = (memccpy)(B + 64 + j, A + 64 + i, c, n);
		CHECK(p == (first < 0 ? 0 : B + 64 + j + first + 1)); CHECK(!rcmp(B, R, 512));
	}
	printf("copies, compares and searches: %d wrong\n", bad); bad = 0;

	for (int r = 0; r < 20000; r++) {
		int n = rnd() % 130, m = rnd() % 40, i = rnd() % 16, j = m;
		unsigned alpha = 1 + rnd() % 3;
		fill(A, alpha); fill(B, alpha);
		if (m <= n && rnd() % 2) memcpy(B, A + i + rnd() % (n - m + 1), m);
		int at = -1;
		for (int k = 0; k + m <= n && at < 0; k++) if (!rcmp(A + i + k, B, m)) at = k;
		unsigned char *p = (memmem)(A + i, n, B, m);
		CHECK(p == (at < 0 ? 0 : A + i + at));
	}
	printf("memmem, short needles: %d wrong\n", bad); bad = 0;
	{ /* long needles, and the shapes that make a naive search slow */
		int big = 1 << 20; unsigned char *h = malloc(big), *nd = malloc(big);
		int n = 0, i = 0, j = 0;
		memset(h, 'a', big); memset(nd, 'a', big);
		nd[4999] = 'b';
		CHECK((memmem)(h, big, nd, 5000) == 0);
		h[big - 1] = 'b';
		CHECK((memmem)(h, big, nd, 5000) == h + big - 5000);
		for (int m = 1; m < 700; m += 13) { nd[0] = 'x'; memset(nd + 1, 'a', m); h[big / 2] = 'x'; CHECK((memmem)(h, big, nd, m + 1) == h + big / 2); }
		printf("memmem, long: %d wrong\n", bad); bad = 0;
		free(h); free(nd);
	}
	/* strings that end with the last byte of memory */
	for (int n = 0; n <= 70; n++) {
		int i = 0, j = 0;
		unsigned char *e = edge(n);
		for (int k = 0; k < n; k++) e[k] = 'a' + k % 23;
		CHECK((memchr)(e, 'Z', n) == 0);
		CHECK((memrchr)(e, 'Z', n) == 0);
		CHECK((memcmp)(e, e, n) == 0);
		CHECK((memmem)(e, n, "zZ", 2) == 0);
		CHECK((memcpy)(A, e, n) == A);
		CHECK((memccpy)(A, e, 'Z', n) == 0);
		(memset)(e, 1, n); (memmove)(e, e, n);
		CHECK(n == 0 || e[n - 1] == 1);
		if (n) { /* a match in the last byte, asked with a length past the end, as memchr may be */
			e[n - 1] = 'Q';
			CHECK((memchr)(e, 'Q', (size_t)-1) == e + n - 1);
		}
	}
	printf("at the end of memory: %d wrong\n", bad); bad = 0;

	unsigned char s[16] = "abcdefghij", d[16];
	memset(d, '.', 16); (swab)(s, d, 6); printf("swab 6: %.8s\n", d);
	memset(d, '.', 16); (swab)(s, d, 7); printf("swab 7: %.5s %c\n", d, d[7]);
	memset(d, '.', 16); (swab)(s, d, 1); printf("swab 1: %c%c\n", d[1], d[2]);
	memset(d, '.', 16); (swab)(s, d, 0); (swab)(s, d, -4); printf("swab 0 and less: %c%c\n", d[0], d[1]);

	int n = 0, i = 0, j = 0;
	CHECK((ffs)(0) == 0); CHECK((ffsl)(0) == 0); CHECK((ffsll)(0) == 0);
	for (int b = 0; b < 64; b++) {
		unsigned long long v = 1ull << b | (b < 63 ? rnd() % 2 * (1ull << 63) : 0);
		CHECK((ffsll)((long long)v) == b + 1);
		if (b < 32) CHECK((ffs)((int)(unsigned)v ? (int)(unsigned)v : 0) == b + 1);
		if (b < 8 * (int)sizeof(long)) CHECK((ffsl)((long)(1ul << b)) == b + 1);
	}
	CHECK((ffs)(-1) == 1); CHECK((ffs)((int)0x80000000u) == 32); CHECK((ffsll)(1ll << 40) == 41);
	printf("ffs: %d wrong\n", bad);
	return 0;
}
