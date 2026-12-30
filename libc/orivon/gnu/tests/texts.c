// Numbered arguments past the ninth, scanf's corners, strcasestr against a plain search and on long texts, argz and envz, wide calls,
// char8_t, twalk_r, BSD's and System V's signal calls, langinfo's months, the locale's further categories, C23's bits.
#define _GNU_SOURCE
#include <argz.h>
#include <ctype.h>
#include <envz.h>
#include <errno.h>
#include <fstab.h>
#include <inttypes.h>
#include <langinfo.h>
#include <limits.h>
#include <locale.h>
#include <mcheck.h>
#include <search.h>
#include <signal.h>
#include <stdbit.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/single_threaded.h>
#include <sys/sysmacros.h>
#include <sys/un.h>
#include <time.h>
#include <uchar.h>
#include <unistd.h>
#include <wchar.h>

static unsigned seed = 3;
static unsigned next(unsigned below)
{
	seed = seed * 1103515245u + 12345u;
	return (seed >> 8) % below;
}

static void list(const char *what, int e, const char *z, size_t n)
{
	printf("%s %d %zu:", what, e, n);
	for (size_t i = 0; i < n; i++) putchar(z[i] ? z[i] : '|');
	printf("\n");
}

static int order(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static void node(const void *n, VISIT v, void *closure)
{
	int *at = closure;
	if (v == postorder || v == leaf) printf(" %d", **(int *const *)n);
	at[v]++;
}

static volatile int handled;
static void handler(int sig) { handled++; }

int main(void)
{
	printf("%12$d %11$s %1$d %10$.3f %2$d%3$d%4$d%5$d%6$d%7$d%8$d%9$d\n", 1, 2, 3, 4, 5, 6, 7, 8, 9, 10.5, "eleven", 12);
	printf("[%2$*11$d][%3$-*10$.*12$f] %1$d%4$d%5$d%6$d%7$d%8$d%9$d\n", 1, 2, 3.14159, 4, 5, 6, 7, 8, 9, 8, 6, 2);
	char t[200];
	wchar_t w[200];
	swprintf(w, 200, L"%12$d %11$s %1$d %9$d %2$d%3$d%4$d%5$d%6$d%7$d%8$d%10$d", 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, "eleven", 12);
	printf("%ls\n", w);
	int a[12] = { 0 };
	int r = sscanf("1 2 3 4 5 6 7 8 9 10 11", "%11$d%10$d%9$d%8$d%7$d%6$d%5$d%4$d%3$d%2$d%1$d", a, a + 1, a + 2, a + 3, a + 4, a + 5, a + 6, a + 7, a + 8, a + 9, a + 10);
	printf("%d", r);
	for (int i = 0; i < 11; i++) printf(" %d", a[i]);
	printf("\n");

	static const char *in[] = { "0x", "0xg", "-0xz", "8E", "8Ex", "8E+", "8e5", "0x1p", "0x1pz", ".", "1.", "inf", "infx", "nan(", "nan(ab", "in", "+", "1'0", "12abc", "" };
	for (int i = 0; i < 20; i++) {
		unsigned x = 77;
		float f = 77;
		int n = -1;
		char rest[20] = "-";
		r = sscanf(in[i], "%x%n%19s", &x, &n, rest);
		printf("[%s] x %d %u %d %s", in[i], r, x, n, rest);
		n = -1;
		strcpy(rest, "-");
		r = sscanf(in[i], "%f%n%19s", &f, &n, rest);
		printf(" | f %d %g %d %s\n", r, f, n, rest);
	}
	memset(t, '.', 9);
	t[9] = 0;
	r = sscanf("ab", "%5c", t);
	printf("%d [%s]", r, t);
	r = sscanf("", "%5c", t);
	printf(" %d", r);
	char *m = 0;
	r = sscanf("abc", "%5mc", &m);
	printf(" %d %.3s", r, m);
	free(m);
	wchar_t wide[8] = L".......";
	r = sscanf("xy", "%4lc", wide);
	printf(" %d [%ls]\n", r, wide);
	unsigned u = 7;
	r = sscanf("101", "%b", &u);
	printf("%d %u", r, u);
	r = sscanf("0b110", "%b", &u);
	printf(" %d %u", r, u);
	r = sscanf("129", "%b", &u);
	printf(" %d %u", r, u);
	uint64_t big = 0;
	r = sscanf("1111000011110000111100001111000011110000", "%" SCNb64, &big);
	printf(" %d %" PRIx64 " %" PRIb64 "\n", r, big, (uint64_t)5);

	int wrong = 0;
	for (int i = 0; i < 200000; i++) {
		char h[80], n[20];
		int l = next(79), k = next(i % 3 ? 6 : 19);
		for (int j = 0; j < l; j++) h[j] = "abAB"[next(i % 2 ? 4 : 3)];
		for (int j = 0; j < k; j++) n[j] = "abAB"[next(i % 2 ? 4 : 3)];
		h[l] = n[k] = 0;
		if (k && l > k && next(2)) for (int at = next(l - k), j = 0; j < k; j++) n[j] = next(2) ? toupper(h[at + j]) : tolower(h[at + j]);
		char *plain = 0;
		for (char *p = h; !plain && p <= h + l; p++) if (!strncasecmp(p, n, k)) plain = p;
		wrong += strcasestr(h, n) != plain;
	}
	printf("strcasestr wrong %d\n", wrong);
	size_t n = 1 << 20;
	char *h = malloc(n + 1), *needle = malloc(n / 2 + 1);
	memset(h, 'a', n), h[n] = 0;
	memset(needle, 'A', n / 2), needle[n / 2 - 1] = 'b', needle[n / 2] = 0;
	printf("a long one %d", strcasestr(h, needle) == 0);
	h[n - 1] = 'B';
	printf(" %d", strcasestr(h, needle) == h + n - n / 2);
	needle[0] = 'b';
	printf(" %d\n", strcasestr(h, needle) == 0);

	char *z;
	size_t len;
	char *words[] = { "one", "two", "", "three", 0 };
	r = argz_create(words, &z, &len);
	list("create", r, z, len);
	printf("count %zu\n", argz_count(z, len));
	r = argz_add(&z, &len, "four"), list("add", r, z, len);
	r = argz_add_sep(&z, &len, ":five::six:", ':'), list("add_sep", r, z, len);
	r = argz_append(&z, &len, "x\0y", 4), list("append", r, z, len);
	r = argz_insert(&z, &len, argz_next(z, len, z), "between"), list("insert", r, z, len);
	r = argz_insert(&z, &len, 0, "last"), list("insert at end", r, z, len);
	argz_delete(&z, &len, z), list("delete", 0, z, len);
	unsigned replaced = 1;
	r = argz_replace(&z, &len, "e", "EE", &replaced), list("replace", r, z, len);
	printf("replaced %u\n", replaced);
	char *v[32];
	argz_extract(z, len, v);
	printf("extract %s %s %d\n", v[0], v[1], v[argz_count(z, len)] == 0);
	argz_stringify(z, len, ',');
	printf("%s\n", z);
	free(z);
	r = argz_create_sep("::", ':', &z, &len);
	printf("nothing %d %d %zu\n", r, !z, len);
	r = argz_create_sep("PATH=/bin:HOME:TERM=vt", ':', &z, &len);
	list("envz", r, z, len);
	printf("%s %s %d %d\n", envz_get(z, len, "PATH"), envz_entry(z, len, "TERM"), !envz_get(z, len, "HOME"), !envz_entry(z, len, "PAT"));
	r = envz_add(&z, &len, "PATH", "/usr"), list("envz_add", r, z, len);
	r = envz_add(&z, &len, "NONE", 0), list("envz_add", r, z, len);
	r = envz_merge(&z, &len, "TERM=x\0NEW=1", 13, 0), list("merge", r, z, len);
	r = envz_merge(&z, &len, "TERM=x\0NEW=2", 13, 1), list("override", r, z, len);
	envz_strip(&z, &len), list("strip", 0, z, len);
	envz_remove(&z, &len, "PATH"), list("remove", 0, z, len);

	printf("%ls %d", wcschrnul(L"hello", L'l'), *wcschrnul(L"hello", L'z'));
	size_t took = wcslcpy(w, L"abcdef", 4);
	printf(" %zu %ls", took, w);
	took = wcslcat(w, L"xyz", 6);
	printf(" %zu %ls", took, w);
	printf(" %d %lld\n", (int)(wmempcpy(w, L"qr", 2) - w), (long long)wcstoq(L"-123456789012", 0, 10));
	setlocale(LC_ALL, "C.UTF-8");
	static const char *utf = "a\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80";
	mbstate_t s1, s2;
	memset(&s1, 0, sizeof s1), memset(&s2, 0, sizeof s2);
	char8_t c = 0;
	const char *at = utf;
	for (int i = 0; i < 12; i++) {
		size_t k = mbrtoc8(&c, at, strlen(at) + 1, &s1);
		char out[MB_LEN_MAX] = "";
		size_t o = c8rtomb(out, c, &s2);
		printf("%zd:%02x>%zd ", (ssize_t)k, c, (ssize_t)o);
		if ((ssize_t)k > 0) at += k;
	}
	printf("\n");
	memset(&s1, 0, sizeof s1);
	size_t bad = mbrtoc8(&c, "\xff", 1, &s1);
	memset(&s2, 0, sizeof s2);
	size_t worse = c8rtomb(t, 0x80, &s2);
	printf("wrong bytes %zd %zd\n", (ssize_t)bad, (ssize_t)worse);

	void *root = 0;
	int keys[] = { 5, 2, 8, 1, 9, 3 }, visits[4] = { 0 };
	for (int i = 0; i < 6; i++) tsearch(keys + i, &root, order);
	printf("tree:");
	twalk_r(root, node, visits);
	printf(" ends %d %d\n", visits[preorder] == visits[endorder], visits[postorder] + visits[leaf]);

	signal(SIGUSR1, handler);
	int old = sigblock(sigmask(SIGUSR1) | sigmask(SIGHUP));
	raise(SIGUSR1);
	printf("held %d %d", handled, siggetmask() == (sigmask(SIGUSR1) | sigmask(SIGHUP)));
	sigsetmask(old);
	printf(" %d %d\n", handled, siggetmask());
	printf("%d %d", sysv_signal(SIGUSR2, handler) == SIG_DFL, SIGCLD == SIGCHLD);
	gsignal(SIGUSR2);
	printf(" %d %d", handled, ssignal(SIGUSR2, SIG_IGN) == SIG_DFL);
	errno = 0;
	void (*was)(int) = sysv_signal(1000, handler);
	printf(" %d %d\n", was == SIG_ERR, errno == EINVAL);
	sigval_t value = { .sival_int = 4 };
	printf("%d %s", value.sival_int, nl_langinfo(ALTMON_1));
	printf(" %s [%s] [%s] [%s]", nl_langinfo(ALTMON_12), nl_langinfo(DECIMAL_POINT), nl_langinfo(CURRENCY_SYMBOL), nl_langinfo(CRNCYSTR));
	printf(" [%s]\n", nl_langinfo(NEGATIVE_SIGN));
	printf("%s", setlocale(LC_ALL, "C"));
	printf(" %s", setlocale(LC_PAPER, 0));
	printf(" %d", setlocale(LC_MEASUREMENT, "C.UTF-8") != 0);
	printf(" %s", setlocale(LC_MEASUREMENT, 0));
	printf(" %d %d\n", setlocale(13, "") == 0, LC_ALL_MASK & LC_PAPER_MASK ? 1 : 0);
	printf("%u %u %u %u %u %u %u\n", stdc_leading_zeros((unsigned char)1), stdc_trailing_ones(7u), stdc_count_ones(255ull), stdc_bit_width(300u),
		stdc_bit_ceil(300u), stdc_bit_floor(300u), stdc_first_trailing_one(8u));
	printf("%u %u %u %d %u\n", stdc_leading_ones_us(0xff00), stdc_count_zeros((unsigned short)1), stdc_first_leading_zero(0xffffffffu), stdc_has_single_bit(64u), stdc_bit_ceil_uc(0));
	unsigned long long d = gnu_dev_makedev(259, 70000);
	printf("%u %u\n", gnu_dev_major(d), gnu_dev_minor(d));
	struct sockaddr_un un;
	strcpy(un.sun_path, "/tmp/x");
	printf("%d\n", (int)SUN_LEN(&un));
	mtrace(), muntrace();
	printf("%d\n", setfsent() == !access("/etc/fstab", R_OK));
	return 0;
}
