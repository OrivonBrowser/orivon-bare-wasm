// covers: f:fgetwc f:fgetwc_unlocked f:fgetws f:fgetws_unlocked f:fputwc f:fputwc_unlocked f:fputws f:fputws_unlocked f:getwc f:getwc_unlocked f:getwchar f:getwchar_unlocked
// covers: f:putwc f:putwc_unlocked f:putwchar f:putwchar_unlocked f:ungetwc f:fwide f:wprintf f:fwprintf f:swprintf f:vwprintf f:vfwprintf f:vswprintf
// covers: f:wscanf f:fwscanf f:swscanf f:vwscanf f:vfwscanf f:vswscanf f:open_wmemstream f:wcsftime f:wcsftime_l f:wcstod f:wcstof f:wcstold f:wcstol f:wcstoll f:wcstoul f:wcstoull
#include <stdio.h>
#include <wchar.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <errno.h>
#include <limits.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>

static void say(const char *what, const wchar_t *s) { printf("%s [", what); for (; *s; s++) printf(*s < 127 && *s >= 32 ? "%c" : "\\x%x", (unsigned)*s); printf("]\n"); }
static int vs(wchar_t *d, size_t n, const wchar_t *f, ...) { va_list a; va_start(a, f); int r = vswprintf(d, n, f, a); va_end(a); return r; }
static int vfp(FILE *o, const wchar_t *f, ...) { va_list a; va_start(a, f); int r = vfwprintf(o, f, a); va_end(a); return r; }
static int vp(const wchar_t *f, ...) { va_list a; va_start(a, f); int r = vwprintf(f, a); va_end(a); return r; }
static int vsc(const wchar_t *s, const wchar_t *f, ...) { va_list a; va_start(a, f); int r = vswscanf(s, f, a); va_end(a); return r; }
static int vfsc(FILE *i, const wchar_t *f, ...) { va_list a; va_start(a, f); int r = vfwscanf(i, f, a); va_end(a); return r; }
static int vsci(const wchar_t *f, ...) { va_list a; va_start(a, f); int r = vwscanf(f, a); va_end(a); return r; }
static FILE *shared;
static void *thread(void *arg) { for (int i = 0; i < 200; i++) fputws(L"line-\xe9\x1f600\n", shared); return 0; }

int main(void) {
	setlocale(LC_ALL, "C.UTF-8");
	wchar_t w[256]; int r;
	r = swprintf(w, 256, L"%d %5.2f|%-4ls|%.2ls|%s|%c%lc%%|%#x %+i %05d %e %g %zu %lld", -42, 3.14159, L"ab", L"wxyz", "\xc3\xa9z", 'q', (wint_t)0x20ac, 255u, 5, -7, 1234.5, 0.0001, (size_t)9, -5000000000ll); printf("%d ", r); say("sw", w);
	r = swprintf(w, 256, L"%*.*f|%-*d|%.3s|%6ls|", 9, 2, -2.5, 6, 12, "\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80x", L"\x4e00", (wint_t)'k'); printf("%d\n", r >= 0 ? r : -1);
	r = swprintf(w, 256, L"%2$s-%1$d", 7, "two"); printf("%d ", r); say("pos", w);
	for (int n = 0; n <= 7; n++) { wmemset(w, L'#', 16); errno = 0; r = swprintf(w, n, L"abcde"); printf("swprintf %d: %d", n, r < 0 ? -1 : r); if (r >= 0) printf(" %ls", w); printf(" past=%c\n", (int)w[n] == '#' ? '#' : '?'); }
	{ int n1 = -1; r = swprintf(w, 256, L"ab%ncd", &n1); printf("%%n %d %d\n", r, n1); errno = 0; r = swprintf(w, 256, L"%s", "\xff"); printf("bad mb: %d %d\n", r < 0, errno == EILSEQ); errno = 0; r = swprintf(w, 256, L"%m"); printf("%%m %d\n", r > 0); }
	r = vs(w, 256, L"%d-%ls", 3, L"\xe9"); printf("%d ", r); say("vs", w);
	/* a file: orientation, writing, reading */
	shared = fopen("w.txt", "w+");
	{ int a = fwide(shared, 0), b = fwide(shared, 1) > 0, c = fwide(shared, -1) > 0, d = fwide(shared, 0) > 0; printf("fwide new: %d %d %d %d\n", a, b, c, d); }
	{ int a = fputwc(L'h', shared), b = putwc(0xe9, shared), c = fputwc_unlocked(0x20ac, shared), d = putwc_unlocked(0x1f600, shared); printf("put %d %d %d %d\n", a, b, c, d); }
	{ int a = fputws(L"i there\n", shared) >= 0, b = fputws_unlocked(L"second\x4e00\n", shared) >= 0; printf("puts %d %d\n", a, b); }
	{ int a = fwprintf(shared, L"%d %ls\n", 12, L"a\xe9"), b = vfp(shared, L"%s|%lc\n", "xy", (wint_t)0x3b1); printf("fwprintf %d %d\n", a, b); }
	
	fflush(shared); long size = ftell(shared); printf("size %ld\n", size);
	rewind(shared);
	{ unsigned a = fgetwc(shared), b = getwc(shared), c = fgetwc_unlocked(shared), d = getwc_unlocked(shared); printf("get %x %x %x %x\n", a, b, c, d); }
	{ unsigned a = ungetwc(0x4e8c, shared), b = fgetwc(shared); int c = ungetwc(WEOF, shared) == WEOF; printf("unget %x %x %d\n", a, b, c); }
	if (fgetws(w, 4, shared)) say("gets4", w);
	if (fgetws(w, 100, shared)) say("rest", w);
	if (fgetws_unlocked(w, 100, shared)) say("unlocked", w);
	w[0] = 'k'; printf("n1 %d\n", fgetws(w, 1, shared) != 0);
	{ int d = 0; wchar_t s[16] = L""; if (fgetws(w, 100, shared)) say("third", w); r = fwscanf(shared, L"%d %ls", &d, s); printf("scan %d %d ", r, d); say("", s); r = vfsc(shared, L" %3c", s); s[3] = 0; printf("vscan %d ", r); say("", s); }
	while (fgetwc(shared) != WEOF) ;
	printf("eof %d %d %d\n", feof(shared) != 0, ferror(shared) != 0, fgetws(w, 9, shared) == 0);
	fclose(shared);
	{ FILE *f = fopen("bad.txt", "w"); fputs("ab\xff\xc3", f); fclose(f); f = fopen("bad.txt", "r"); errno = 0; wint_t a = fgetwc(f), b = fgetwc(f), c = fgetwc(f); printf("bad: %x %x %d %d %d\n", (unsigned)a, (unsigned)b, c == WEOF, errno == EILSEQ, ferror(f) != 0); fclose(f);
		f = fopen("bad.txt", "w"); fputs("a\xe2\x82", f); fclose(f); f = fopen("bad.txt", "r"); a = fgetwc(f); errno = 0; b = fgetwc(f); printf("cut: %x %d\n", (unsigned)a, b == WEOF); fclose(f); }
	/* four threads on one wide stream: whole lines */
	shared = fopen("t.txt", "w+"); pthread_t t[4]; for (int i = 0; i < 4; i++) pthread_create(&t[i], 0, thread, 0); for (int i = 0; i < 4; i++) pthread_join(t[i], 0);
	rewind(shared); { int good = 0, other = 0; while (fgetws(w, 64, shared)) if (!wcscmp(w, L"line-\xe9\x1f600\n")) good++; else other++; printf("threads: %d %d\n", good, other); } fclose(shared);
	/* text much longer than the stream's buffer, a character across each of its edges */
	{ FILE *f = fopen("long.txt", "w+"); for (int i = 0; i < 2000; i++) fputws(L"line-\xe9\x1f600\n", f); fputws(L"z\x4e00", f);
		rewind(f); int lines = 0; long chars = 0; while (fgetws(w, 64, f)) lines++, chars += wcslen(w); printf("long: %d %ld %d %d\n", lines, chars, feof(f) != 0, ferror(f) != 0);
		rewind(f); long n = 0; while (fgetwc(f) != WEOF) n++; printf("long by one: %ld %d %d\n", n, feof(f) != 0, ferror(f) != 0);
		for (int size = 1; size <= 9; size++) { rewind(f); char room[16]; setvbuf(f, 0, _IOFBF, 0); n = 0; while (fgetws(w, size + 1, f) && n < 100000) n += wcslen(w); if (n != chars) printf("size %d: %ld\n", size, n); }
		fclose(f); }
	/* memory */
	{ wchar_t *p = 0; size_t n = 99; FILE *m = open_wmemstream(&p, &n); printf("wms %d wide %d\n", m != 0, fwide(m, 0) > 0); fflush(m); printf("empty %zu %d\n", n, p[0] == 0);
		fwprintf(m, L"%ls %d", L"\xe9\x1f600", 5); fflush(m); printf("%zu ", n); say("wm", p);
		printf("seek %d ", fseek(m, 1, SEEK_SET)); fputwc(L'Z', m); fflush(m); printf("%zu ", n); say("", p);
		fseek(m, 8, SEEK_SET); fputwc(L'e', m); fflush(m); printf("%zu %x %x %x\n", n, (unsigned)p[6], (unsigned)p[8], (unsigned)p[9]);
		fseek(m, 0, SEEK_END); fwprintf(m, L"<%d|%c|%.1f|%5s|%lc>", -12, 'q', 2.5, "ab", (wint_t)0x4e00); fflush(m); say("fmt", p); for (int i = 0; i < 100000; i++) fputwc(L'a' + i % 26, m); fclose(m); printf("big %zu %lc %d\n", n, (wint_t)p[n - 1], p[n] == 0); free(p); }
	/* scanning strings */
	{ int a = 0, b = 0; wchar_t s[32] = {0}; char c[32] = {0}; double d = 0; int n = 0;
		r = swscanf(L"12 0x1f word\x4e00 2.5e1 tail", L"%d %i %ls %lf%n", &a, &b, s, &d, &n); printf("%d %d %d %g %d ", r, a, b, d, n); say("", s);
		r = swscanf(L"\xe9t\xe9 abc123", L"%s %[a-z]%d", c, s, &a); printf("%d %s %d ", r, c, a); say("", s);
		r = swscanf(L"", L"%d", &a); printf("empty %d, ", r); r = swscanf(L"x", L"%d", &a); printf("mismatch %d, ", r); r = swscanf(L"42", L"%*d%n", &n); printf("suppressed %d %d\n", r, n);
		wchar_t *mp = 0; r = swscanf(L"alloc me", L"%mls", &mp); printf("m %d ", r); if (r == 1) say("", mp); else puts(""); free(mp);
		r = vsc(L"9,8", L"%d,%d", &a, &b); printf("vsw %d %d %d\n", r, a, b); }
	/* numbers */
	{ static const wchar_t *f[] = { L"  3.5rest", L"-0x1.8p1", L"inf", L"-INFINITY", L"nan", L"1e400", L"1e-400", L".", L"", L"0x", L"1.5e", L"\x2003" L"7" };
		for (int i = 0; i < 12; i++) { wchar_t *e; errno = 0; double d = wcstod(f[i], &e); int er = errno; float g = wcstof(f[i], 0); long double h = wcstold(f[i], 0); printf("d%d %g %g %Lg %td %d\n", i, d, (double)g, h, e - f[i], er == ERANGE); }
		static const wchar_t *s[] = { L" 123x", L"-123", L"+0x1F", L"017", L"99999999999999999999", L"-99999999999999999999", L"zz", L"", L"0x", L"  -0" };
		for (int i = 0; i < 10; i++) { wchar_t *e; errno = 0; long a = wcstol(s[i], &e, 0); int er = errno == ERANGE; errno = 0; long long b = wcstoll(s[i], 0, 0); unsigned long c = wcstoul(s[i], 0, 0); unsigned long long d = wcstoull(s[i], 0, 0); printf("l%d %d %d %lld %ld %lld %td %d\n", i, a == LONG_MAX, a == LONG_MIN, a == LONG_MAX || a == LONG_MIN ? 0ll : (long long)a, (long)c, (long long)d, e - s[i], er); printf("  ll %lld\n", b); }
		wchar_t *e; errno = 0; long z = wcstol(L"Zz!", &e, 36); printf("base36 %ld [%ls], base2 %llu\n", z, e, wcstoull(L"101", 0, 2)); errno = 0; z = wcstol(L"1", 0, 1); printf("bad base %ld %d\n", z, errno == EINVAL); }
	/* time */
	{ struct tm tm = { .tm_year = 124, .tm_mon = 1, .tm_mday = 29, .tm_hour = 13, .tm_min = 5, .tm_sec = 9, .tm_wday = 4, .tm_yday = 59 };
		locale_t l = newlocale(LC_ALL_MASK, "C", 0);
		size_t n = wcsftime(w, 256, L"%Y-%m-%d %H:%M:%S %a %A %b %B %j %p %e|%I %y %% \x4e00 %F %T %D %h %c %x %X %V %G %u %w %U %W %C %R %r %n%t", &tm); printf("%zu ", n); say("ft", w);
		n = wcsftime_l(w, 256, L"%A %B %d", &tm, l); printf("%zu ", n); say("ftl", w);
		printf("short %zu %zu exact %zu\n", wcsftime(w, 4, L"%Y", &tm), wcsftime(w, 0, L"%Y", &tm), wcsftime(w, 5, L"%Y", &tm)); }
	fflush(stdout);
	/* standard input and output, turned wide */
	{ FILE *f = fopen("in.txt", "w"); fputs("\xc3\xa9x 41 end\n", f); fclose(f);
		if (!freopen("in.txt", "r", stdin)) return 2;
		wint_t a = getwchar(), b = getwchar_unlocked(); int d = 0; wchar_t s[8]; int n = wscanf(L"%d", &d), m = vsci(L"%ls", s);
		printf("stdin %x %x %d %d %d %ls\n", (unsigned)a, (unsigned)b, n, d, m, s); fflush(stdout); }
	{ int real = dup(1); if (!freopen("out.txt", "w", stdout)) return 3;
		int a = putwchar(0xe9), b = putwchar_unlocked(L'!'), c = wprintf(L" %d %ls", 5, L"\x20ac"), d = vp(L" %s\n", "v");
		fclose(stdout); FILE *f = fopen("out.txt", "r"); char line[64] = {0}; fgets(line, 63, f); fclose(f);
		char x[128]; int k = snprintf(x, sizeof x, "stdout wide: %d %d %d %d %s", a, b, c, d, line);
		if (write(real, x, k) != k) return 4; }
	return 0;
}
