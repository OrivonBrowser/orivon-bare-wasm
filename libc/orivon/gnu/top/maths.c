// The calls of C23 that musl's maths has none of, and the older names glibc keeps, for each of the three types.
#define _GNU_SOURCE
#include <float.h>
#include <math.h>
#include <stdint.h>

#define TYPE double
#define WORD uint64_t
#define DIGITS 52
#define N(name) name
#include "maths_of.h"

#define TYPE float
#define WORD uint32_t
#define DIGITS 23
#define N(name) name##f
#include "maths_of.h"

#define TYPE long double
#define WORD unsigned __int128
#define DIGITS 112
#define N(name) name##l
#include "maths_of.h"

#undef isnanf
int isnanf(float x) { return __builtin_isnan(x); }
int isnanl(long double x) { return __builtin_isnan(x); }
int isinff(float x) { return __builtin_isinf(x) ? (__builtin_signbit(x) ? -1 : 1) : 0; }
int isinfl(long double x) { return __builtin_isinf(x) ? (__builtin_signbit(x) ? -1 : 1) : 0; }

float gammaf(float x) { return lgammaf(x); }
double gamma(double x) { return lgamma(x); }
long double gammal(long double x) { return lgammal(x); }

long double significandl(long double x)
{
	return isfinite(x) && x != 0 ? scalbnl(x, -ilogbl(x)) : x;
}

long double scalbl(long double x, long double n)
{
	if (x != x || n != n) return x * n;
	if (!isfinite(n)) return n > 0 ? x * n : x / -n;
	if (rintl(n) != n) return (n - n) / (n - n);
	return scalbnl(x, n > 65000 ? 65000 : n < -65000 ? -65000 : (int)n);
}

/* The current way of rounding is this one, always. */
double roundeven(double x) { return rint(x); }
float roundevenf(float x) { return rintf(x); }
long double roundevenl(long double x) { return rintl(x); }
