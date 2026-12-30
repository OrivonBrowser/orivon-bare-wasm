// covers: f:btowc f:wctob f:mbrlen f:mbrtoc16 f:mbrtoc32 f:mbrtowc f:mbsinit f:mbsnrtowcs f:mbsrtowcs f:wcrtomb f:wcsnrtombs f:wcsrtombs f:c16rtomb f:c32rtomb
#include <wchar.h>
#include <uchar.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <pthread.h>

static const char *err(void) { return errno == EILSEQ ? "EILSEQ" : errno == EINVAL ? "EINVAL" : errno == 0 ? "0" : "other"; }
static unsigned hash = 2166136261u;
static void mix(long v) { hash = (hash ^ (unsigned)v) * 16777619u; }
static int enc(unsigned c, unsigned char *o) {
	if (c < 0x80) { o[0] = c; return 1; }
	if (c < 0x800) { o[0] = 0xc0 | c >> 6; o[1] = 0x80 | (c & 63); return 2; }
	if (c < 0x10000) { o[0] = 0xe0 | c >> 12; o[1] = 0x80 | (c >> 6 & 63); o[2] = 0x80 | (c & 63); return 3; }
	o[0] = 0xf0 | c >> 18; o[1] = 0x80 | (c >> 12 & 63); o[2] = 0x80 | (c >> 6 & 63); o[3] = 0x80 | (c & 63); return 4;
}
static void bytes(const char *s, int n) {
	wchar_t w = 0xdead; mbstate_t st = {0}; errno = 0;
	printf("bytes"); for (int i = 0; i < n; i++) printf(" %02x", (unsigned char)s[i]);
	long r = mbrtowc(&w, s, n, &st);
	printf(": %ld", r); if (r >= 0) printf(" U+%04X", (unsigned)w); if (r == -1) printf(" %s", err()); if (r == -2) printf(" init=%d", mbsinit(&st)); printf("\n");
}
static void *thread(void *arg) {
	long bad = 0; const char *s = "a\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80";
	for (int i = 0; i < 3000; i++) {
		wchar_t w; const char *p = s; int n = 0; size_t r; mbstate_t st = {0};
		while ((r = mbrtowc(&w, p, 1, &st)) != 0) { if (r == (size_t)-1) { bad++; break; } p++; n += r != (size_t)-2; }
		bad += n != 4;
	}
	return (void *)bad;
}
int main(void) {
	for (int u = 0; u < 2; u++) {
		printf("== %s %d\n", u ? "C.UTF-8" : "C", setlocale(LC_ALL, u ? "C.UTF-8" : "C") != 0);
		printf("MB_CUR_MAX fits %d\n", u ? MB_CUR_MAX >= 4 && MB_CUR_MAX <= MB_LEN_MAX : MB_CUR_MAX == 1);
		printf("btowc:"); for (int c = -1; c < (u ? 256 : 128); c++) { wint_t w = btowc(c); if (w != WEOF && w != (wint_t)c) printf(" %d>%x", c, (unsigned)w); else if (w == WEOF && c >= 0 && !(u && c >= 128)) printf(" %d!", c); else if (w != WEOF && u && c >= 128) printf(" %d=", c); } printf("\n");
		int same = 0; for (unsigned c = 0; c < 128; c++) same += wctob(c) == (int)c; for (unsigned c = 0x800; c < 0x2000; c++) same += wctob(c) != EOF; printf("wctob %d, %d %d %d\n", same, wctob(WEOF), wctob('a'), wctob(0x100));
		/* every code point, out and back */
		long ok = 0, refused = 0, wrong = 0;
		for (unsigned c = 0; c <= (u ? 0x10ffff : 127u); c += c < 0x20000 ? 1 : 7) {
			char o[MB_LEN_MAX]; mbstate_t st = {0};
			size_t r = wcrtomb(o, c, &st);
			if (r == (size_t)-1) { refused++; continue; }
			if (u) { unsigned char e[4] = {0}; int n = enc(c, e); if (r != n || memcmp(o, e, n)) wrong++; }
			wchar_t back = 0; mbstate_t st2 = {0};
			size_t q = mbrtowc(&back, o, r, &st2);
			if (q != (c ? r : 0) || (unsigned)back != c) wrong++;
			/* the same, a byte at a time, with a state of its own */
			mbstate_t st3 = {0}; back = 0;
			for (size_t k = 0; k < r; k++) { q = mbrtowc(&back, o + k, 1, &st3); if (k + 1 < r ? q != (size_t)-2 || mbsinit(&st3) : q != (c ? 1 : 0) || !mbsinit(&st3)) wrong++; }
			if ((unsigned)back != c) wrong++;
			ok++;
		}
		printf("code points: %ld taken %ld refused %ld wrong\n", ok, refused, wrong);
	}
	/* C.UTF-8: what is not UTF-8 */
	static const struct { const char *s; int n; } b[] = { {"\x80",1},{"\xbf",1},{"\xc0\x80",2},{"\xc1\xbf",2},{"\xc2\x41",2},{"\xc2",1},{"\xe0\x80\x80",3},{"\xe0\x9f\xbf",3},{"\xe0\xa0",2},{"\xed\xa0\x80",3},{"\xed\xbf\xbf",3},{"\xee\x80\x80",3},{"\xef\xbf\xbf",3},
		{"\xf0\x80\x80\x80",4},{"\xf0\x8f\xbf\xbf",4},{"\xf4\x8f\xbf\xbf",4},{"\xfe",1},{"\xff",1},{"\xe2\x82",2},{"\xe2\x28\xa1",3},{"\xf0\x9f\x98",3},{"\0",1},{"a",0} };
	for (int i = 0; i < (int)(sizeof b / sizeof *b); i++) bytes(b[i].s, b[i].n);
	{ mbstate_t st = {0}; errno = 0; size_t r = mbrtowc(0, "\xc3", 1, &st); r = mbrtowc(0, 0, 0, &st); printf("null in the middle: %ld %s\n", (long)r, r == (size_t)-1 ? err() : "-");
		memset(&st, 0, sizeof st); printf("null at start: %ld, init %d %d\n", (long)mbrtowc(0, 0, 0, &st), mbsinit(&st), mbsinit(0));
		wchar_t w = 7; printf("len 0: %ld %d\n", (long)mbrtowc(&w, "a", 0, &st), (int)w);
		memset(&st, 0, sizeof st); long a = mbrlen("\xe2\x82\xac", 3, &st), b = mbrlen("\xe2\x82\xac", 2, &st), c = mbrlen("\xac", 1, &st), d = mbrlen("", 1, 0); printf("mbrlen: %ld %ld %ld %ld\n", a, b, c, d);
		memset(&st, 0, sizeof st); errno = 0; r = mbrlen("\xff", 1, &st); printf("mbrlen bad: %ld %s\n", (long)r, err());
		char o[8]; printf("wcrtomb null: %zu %zu\n", wcrtomb(0, L'x', &st), wcrtomb(o, 0, 0)); }
	/* strings */
	const char *src = "a\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80z";
	for (int max = 0; max <= 7; max++) {
		wchar_t w[16]; for (int i = 0; i < 16; i++) w[i] = 99; const char *p = src; mbstate_t st = {0};
		size_t r = mbsrtowcs(w, &p, max, &st);
		printf("mbsrtowcs %d: %zu at %d last %d\n", max, r, p ? (int)(p - src) : -1, (int)w[r]);
	}
	for (int nms = 0; nms <= 12; nms++) {
		wchar_t w[16] = {0}; const char *p = src; mbstate_t st = {0};
		size_t r = mbsnrtowcs(w, &p, nms, 16, &st);
		printf("mbsnrtowcs %d: %zd", nms, (ssize_t)r);
		/* go on from where it stopped, with the same state */
		if (p && r != (size_t)-1) { size_t q = mbsnrtowcs(w + r, &p, 100, 16 - r, &st); printf(" then %zd %d", (ssize_t)q, p ? (int)(p - src) : -1); }
		printf(" [%x %x %x %x %x]\n", (unsigned)w[0], (unsigned)w[1], (unsigned)w[2], (unsigned)w[3], (unsigned)w[4]);
	}
	{ const char *p = src; size_t r = mbsrtowcs(0, &p, 0, 0); printf("count: %zu kept %d\n", r, p == src);
		p = "ab\xffz"; const char *s0 = p; wchar_t w[8]; errno = 0; r = mbsrtowcs(w, &p, 8, 0); printf("bad: %zd %s at %d %x %x\n", (ssize_t)r, err(), (int)(p - s0), (unsigned)w[0], (unsigned)w[1]); }
	const wchar_t *ws = L"a\xe9\x20ac\x1f600z";
	for (int max = 0; max <= 12; max++) {
		char o[32]; memset(o, '#', 32); const wchar_t *p = ws;
		size_t r = wcsrtombs(o, &p, max, 0);
		printf("wcsrtombs %d: %zu at %d next %02x\n", max, r, p ? (int)(p - ws) : -1, (unsigned char)o[r]);
	}
	for (int nwc = 0; nwc <= 7; nwc++) { char o[32] = {0}; const wchar_t *p = ws; size_t r = wcsnrtombs(o, &p, nwc, 32, 0); printf("wcsnrtombs %d: %zu at %d [%s]\n", nwc, r, p ? (int)(p - ws) : -1, o); }
	{ const wchar_t bad[] = { 'a', 0xd800, 0 }, *p = bad; char o[8]; errno = 0; size_t r = wcsrtombs(o, &p, 8, 0); printf("surrogate: %zd %s at %d\n", (ssize_t)r, err(), (int)(p - bad));
		p = ws; printf("count: %zu\n", wcsrtombs(0, &p, 0, 0)); }
	/* UTF-16 and UTF-32 */
	{ const char *p = src; mbstate_t st = {0}; char16_t c; int left = strlen(src);
		printf("c16:"); for (;;) { size_t r = mbrtoc16(&c, p, left, &st); if (r == 0) break; if (r == (size_t)-3) { printf(" %x(-3)", c); continue; } if (r >= (size_t)-2) { printf(" err %zd", (ssize_t)r); break; } printf(" %x(%zu)", c, r); p += r; left -= r; } printf("\n");
		p = src; left = strlen(src); memset(&st, 0, sizeof st); char32_t d;
		printf("c32:"); for (;;) { size_t r = mbrtoc32(&d, p, left, &st); if (r == 0) break; if (r >= (size_t)-3) { printf(" err"); break; } printf(" %x(%zu)", (unsigned)d, r); p += r; left -= r; } printf("\n");
		/* every byte of the input on its own call */
		memset(&st, 0, sizeof st); printf("c16 by bytes:"); for (p = src; *p; p++) { size_t r = mbrtoc16(&c, p, 1, &st); printf(" %zd", (ssize_t)r); if (r < 5) printf("=%x", c); if (r == 1) { r = mbrtoc16(&c, p + 1, 0, &st); if (r == (size_t)-3) printf(" -3=%x", c); } } printf("\n");
		memset(&st, 0, sizeof st); printf("c32 by bytes:"); for (p = src; *p; p++) { size_t r = mbrtoc32(&d, p, 1, &st); printf(" %zd", (ssize_t)r); if (r < 5) printf("=%x", (unsigned)d); } printf("\n");
		char o[16]; int n = 0; memset(&st, 0, sizeof st);
		static const char16_t u16[] = { 'a', 0xe9, 0x20ac, 0xd83d, 0xde00 };
		for (int i = 0; i < 5; i++) { size_t r = c16rtomb(o + n, u16[i], &st); printf("c16rtomb %x: %zd\n", u16[i], (ssize_t)r); if (r != (size_t)-1) n += r; }
		o[n] = 0; printf("[%s]\n", o);
		memset(&st, 0, sizeof st); errno = 0; size_t r = c16rtomb(o, 0xde00, &st); printf("lone low: %zd %s\n", (ssize_t)r, r == (size_t)-1 ? err() : "-");
		memset(&st, 0, sizeof st); errno = 0; c16rtomb(o, 0xd83d, &st); r = c16rtomb(o, 'a', &st); printf("high then letter: %zd %s\n", (ssize_t)r, r == (size_t)-1 ? err() : "-");
		memset(&st, 0, sizeof st);
		static const char32_t u32[] = { 'a', 0xe9, 0x1f600, 0x10ffff, 0xd800, 0 };
		for (int i = 0; i < 6; i++) { errno = 0; size_t q = c32rtomb(o, u32[i], &st); printf("c32rtomb %x: %zd", (unsigned)u32[i], (ssize_t)q); if (q == (size_t)-1) printf(" %s", err()); else for (size_t k = 0; k < q; k++) printf(" %02x", (unsigned char)o[k]); printf("\n"); memset(&st, 0, sizeof st); } }
	setlocale(LC_ALL, "C.UTF-8");
	{ wchar_t w[8]; char o[16]; printf("mbstowcs %zu wcstombs %zu mblen %d mbtowc %d wctomb %d\n", mbstowcs(w, "a\xc3\xa9", 8), wcstombs(o, L"a\xe9", 16), mblen("\xc3\xa9", 2), mbtowc(w, "\xc3\xa9", 2), wctomb(o, 0x20ac)); }
	pthread_t t[4]; for (int i = 0; i < 4; i++) pthread_create(&t[i], 0, thread, 0);
	for (int i = 0; i < 4; i++) { void *r; pthread_join(t[i], &r); printf("thread %d: %ld wrong\n", i, (long)r); }
	return 0;
}
