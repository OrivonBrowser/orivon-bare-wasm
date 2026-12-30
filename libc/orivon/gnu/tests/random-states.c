// random() and drand48() over states of the caller's own, ecvt_r and fcvt_r, strfromd and its kin, on_exit, and small numbers of the calendar.
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

static void leaving(int status, void *argument)
{
	printf("leaving %d %s\n", status, (char *)argument);
	fflush(stdout);
}
static void plain(void) { printf("atexit\n"); }

int main(void)
{
	static const int sizes[] = { 8, 31, 32, 64, 128, 256, 300 };
	for (int k = 0; k < 7; k++) {
		char state[300] __attribute__((aligned(8)));
		struct random_data d;
		memset(&d, 0, sizeof d);
		int r = initstate_r(2024 + k, state, sizes[k], &d);
		unsigned sum = 0;
		int v = 0;
		printf("state of %d: %d", sizes[k], r);
		for (int i = 0; i < 1000; i++) {
			if (random_r(&d, &v)) printf("failed");
			if (i < 3) printf(" %d", v);
			sum = sum * 31 + v;
		}
		printf(" ... %u", sum);
		srandom_r(7, &d);
		random_r(&d, &v);
		printf(" seeded %d\n", v);
	}
	char one[64], other[128];
	struct random_data d;
	int a, b;
	memset(&d, 0, sizeof d);
	errno = 0;
	int r = initstate_r(1, one, 7, &d);
	printf("too small %d %s\n", r, strerrorname_np(errno));
	initstate_r(1, one, sizeof one, &d);
	random_r(&d, &a);
	r = setstate_r(one, &d);
	random_r(&d, &a);
	memset(other, 0, sizeof other);
	struct random_data e;
	memset(&e, 0, sizeof e);
	initstate_r(1, other, sizeof other, &e);
	random_r(&e, &b);
	printf("setstate %d %d %d\n", r, a, b);
	srandom(42);
	char mine[128];
	memset(&d, 0, sizeof d);
	initstate_r(42, mine, sizeof mine, &d);
	int same = 1;
	for (int i = 0; i < 500; i++) random_r(&d, &a), same &= a == random();
	printf("the same as random() %d\n", same);

	struct drand48_data x;
	memset(&x, 0, sizeof x);
	double f;
	long l, m;
	srand48_r(77, &x);
	srand48(77);
	same = 1;
	for (int i = 0; i < 300; i++) {
		drand48_r(&x, &f), same &= f == drand48();
		lrand48_r(&x, &l), same &= l == lrand48();
		mrand48_r(&x, &m), same &= m == mrand48();
	}
	printf("%.15f %ld %ld as the plain ones %d\n", f, l, m, same);
	unsigned short s[3] = { 1, 2, 3 }, c[7] = { 1, 2, 3, 4, 5, 6, 7 };
	erand48_r(s, &x, &f), nrand48_r(s, &x, &l), jrand48_r(s, &x, &m);
	printf("%.15f %ld %ld %d %d %d\n", f, l, m, s[0], s[1], s[2]);
	seed48_r(s, &x), drand48_r(&x, &f);
	printf("%.15f", f);
	lcong48_r(c, &x), drand48_r(&x, &f), lrand48_r(&x, &l);
	printf(" %.15f %ld\n", f, l);

	static const double values[] = { 0, 1, -2.5, 123.456, 0.00001234, 9.999, 1e20, 5e-7 };
	for (int i = 0; i < 8; i++) {
		int point = 0, sign = 0;
		char t[64] = "";
		r = ecvt_r(values[i], 5, &point, &sign, t, sizeof t);
		printf("ecvt %d %s %d %d", r, t, point, !!sign);
		r = fcvt_r(values[i], 3, &point, &sign, t, sizeof t);
		printf(" fcvt %d %s %d %d", r, t, point, !!sign);
		printf(" small %d\n", ecvt_r(values[i], 5, &point, &sign, t, 3));
	}
	char t[64];
	printf("%d", strfromd(t, sizeof t, "%.3f", 3.14159));
	printf("[%s]", t);
	printf(" %d", strfromf(t, sizeof t, "%g", 0.1f));
	printf("[%s]", t);
	printf(" %d", strfroml(t, sizeof t, "%.10e", 1.0L / 4));
	printf("[%s]", t);
	printf(" %d", strfromd(t, 4, "%a", 1.0));
	printf("[%s]", t);
	printf(" %d", strfromd(0, 0, "%.20G", 1e10));
	printf("\n%lld %llu\n", (long long)strtoq("-9000000000", 0, 10), (unsigned long long)strtouq("0xffffffffff", 0, 16));

	printf("%d %d %d %d\n", dysize(1900), dysize(2000), dysize(2023), dysize(2024));
	struct tm tm = { .tm_year = 100, .tm_mday = 1 };
	setenv("TZ", "UTC0", 1);
	printf("%ld\n", (long)timelocal(&tm));
	struct timespec ts = { 5, 0 };
	printf("getres %d", timespec_getres(&ts, TIME_UTC) == TIME_UTC);
	printf(" %d", ts.tv_sec == 0 && ts.tv_nsec > 0);
	printf(" %d %d\n", timespec_getres(0, TIME_UTC) == TIME_UTC, timespec_getres(&ts, 99));
	unsigned cpu = 99999, node = 99999;
	r = getcpu(&cpu, &node);
	printf("getcpu %d %d %d\n", r, cpu < 4096, node < 4096);
	errno = 0;
	r = getdate_r("2024", &tm);
	unsetenv("DATEMSK");
	printf("getdate_r with no templates %d\n", getdate_r("2024", &tm));
	int master = getpt();
	printf("getpt %d\n", master >= 0);

	printf("on_exit %d", on_exit(leaving, "first"));
	printf(" %d", atexit(plain));
	printf(" %d\n", on_exit(leaving, "second"));
	exit(37);
}
