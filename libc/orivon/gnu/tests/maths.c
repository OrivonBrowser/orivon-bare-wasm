// The calls C23 adds to <math.h> and the older names, in each of the three types, on values of every kind, bit by bit.
// flags: -lm
#define _GNU_SOURCE
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static unsigned long long seed = 88172645463325252ull, sum;
static unsigned long long next(void)
{
	seed ^= seed << 13;
	seed ^= seed >> 7;
	return seed ^= seed << 17;
}
static void add(const void *p, size_t n)
{
	const unsigned char *c = p;
	while (n--) sum = (sum ^ *c++) * 1099511628211ull;
}
static void whole(long long n) { add(&n, sizeof n); }
static void say(const char *what)
{
	printf("%-28s %016llx\n", what, sum);
	sum = 14695981039346656037ull;
}

static double d(void)
{
	static const double some[] = { 0.0, -0.0, 1, -1, 2.5, -2.5, INFINITY, -INFINITY, 4.9e-324, -4.9e-324, 2.2250738585072014e-308, 1.7976931348623157e308,
		-1.7976931348623157e308, 7, -7, 1e300 };
	unsigned long long r = next(), v = next();
	double x;
	if (r % 4 == 0) return some[(r >> 8) % 16];
	if (r % 16 == 1) v = 0x7ff8000000000000ull | (v & 0x8007ffffffffffffull);
	if (r % 16 == 2) v = 0x7ff0000000000001ull | (v & 0x8000000000ffffffull);
	if (r % 4 == 3) return (double)(int)(v % 9) - 4;
	memcpy(&x, &v, 8);
	return x;
}
static float f(void)
{
	unsigned long long r = next();
	unsigned v = next();
	float x;
	if (r % 4 == 0) return (float)d();
	if (r % 16 == 1) v = 0x7fc00000u | (v & 0x803fffffu);
	if (r % 16 == 2) v = 0x7f800001u | (v & 0x800000ffu);
	if (r % 4 == 3) return (int)(v % 9) - 4;
	memcpy(&x, &v, 4);
	return x;
}

// A NaN's own bits are the processor's affair: only that it is one is said.
static void put(double x) { if (isnan(x)) whole(77); else add(&x, 8); }
static void putf(float x) { if (isnan(x)) whole(77); else add(&x, 4); }

#define TWO(name) \
	for (int i = 0; i < 20000; i++) { double x = d(), y = d(); put(name(x, y)); float a = f(), b = f(); putf(name##f(a, b)); } \
	say(#name)

int main(void)
{
	sum = 14695981039346656037ull;
	for (int i = 0; i < 20000; i++) { put(nextup(d())); put(nextdown(d())); putf(nextupf(f())); putf(nextdownf(f())); }
	say("nextup nextdown");
	TWO(fmaximum);
	TWO(fminimum);
	TWO(fmaximum_num);
	TWO(fminimum_num);
	TWO(fmaximum_mag);
	TWO(fminimum_mag);
	TWO(fmaximum_mag_num);
	TWO(fminimum_mag_num);
	for (int i = 0; i < 20000; i++) {
		double x = d(), y = d(), z = i % 3 ? y : x;
		float a = f(), b = f(), c = i % 3 ? b : a;
		whole(!!totalorder(&x, &z) | !!totalordermag(&x, &z) << 1 | !!totalorderf(&a, &c) << 2 | !!totalordermagf(&a, &c) << 3);
	}
	say("totalorder");
	for (int i = 0; i < 20000; i++) {
		double x = d();
		float a = f();
		whole(!!issignaling(x) | !!issubnormal(x) << 1 | !!iszero(x) << 2 | !!iscanonical(x) << 3 | !!iseqsig(x, 1.0) << 4 | !!issignaling(a) << 5 |
			!!issubnormal(a) << 6 | !!iszero(a) << 7);
	}
	say("kinds");
	for (int i = 0; i < 20000; i++) {
		double x = d(), made;
		float a = f(), madef;
		if (!isnan(x)) whole(llogb(x) == FP_LLOGB0 ? 1 : isinf(x) ? 2 : llogb(x));
		if (!isnan(a) && !isinf(a) && a) whole(llogbf(a));
		put(getpayload(&x));
		putf(getpayloadf(&a));
		whole(canonicalize(&made, &x));
		add(&made, 8);
		whole(canonicalizef(&madef, &a));
		add(&madef, 4);
	}
	say("llogb getpayload canonicalize");
	for (int i = 0; i < 20000; i++) {
		static const double some[] = { 0, -0.0, 1, 1.5, -1, 2251799813685247.0, 2251799813685248.0, 4194303, 4194304, 1e300, 123456 };
		double p = i & 1 ? some[next() % 11] : (double)(next() >> (next() % 60)), made = 5;
		float q = i & 1 ? some[next() % 11] : (float)(next() >> (next() % 60)), madef = 5;
		whole(!!setpayload(&made, p)); add(&made, 8);
		whole(!!setpayloadsig(&made, p)); add(&made, 8);
		whole(!!setpayloadf(&madef, q)); add(&madef, 4);
		whole(!!setpayloadsigf(&madef, q)); add(&madef, 4);
	}
	say("setpayload");
	for (int i = 0; i < 20000; i++) {
		double x = d();
		float a = f();
		whole(isnanf(a) ? 2 : !!isinff(a));
		put(significand(x));
	}
	say("isnanf isinff");
	long double l = 1, up = nextupl(l), big = nextdownl(INFINITY), nan;
	printf("long double: %d %d %d %d\n", up > 1, nextdownl(up) == 1, big < INFINITY, nextupl(big) == INFINITY);
	printf("%d", setpayloadl(&nan, 12345));
	printf(" %Lg %d %Lg\n", getpayloadl(&nan), issignaling(nan), getpayloadl(&l));
	printf("%d", setpayloadsigl(&nan, 6));
	printf(" %d %d\n", issignaling(nan), isnanl(nan));
	printf("%d %d %d\n", !!isinfl(-INFINITY), !!isinfl(INFINITY), isinfl(1));
	long double low = -0.0L, zero = 0;
	printf("%d %d %d\n", !!totalorderl(&low, &zero), !!totalorderl(&zero, &low), !!totalordermagl(&zero, &low));
	printf("%ld %Lg %Lg %Lg\n", llogbl(1024), fmaximuml(low, zero), fminimum_numl(NAN, 3), scalbl(3, 4));
	printf("%d", canonicalizel(&nan, &l));
	printf(" %d\n", nan == 1);
	printf("%.3f %.3f %.3Lf\n", gamma(10), gammaf(10), gammal(10));
	printf("%.20f %.20f\n", (double)M_PIf, (double)M_SQRT1_2f);
	printf("%.17Lf %.17Lf %d\n", M_PIl, M_El, sizeof(M_PIl) == sizeof(long double));
	printf("%d %d %d\n", issignaling(SNAN), issignaling(SNANF), issignaling(SNANL));
	printf("%d %d\n", iszero(0), MAXFLOAT > 3e38);
	return 0;
}
