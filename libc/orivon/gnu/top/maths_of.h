// maths.c's functions for one TYPE, whose bits are a WORD with DIGITS of them the fraction; N() makes a function's name.
#define TOP ((WORD)1 << (sizeof(TYPE) * 8 - 1))
#define FRACTION (((WORD)1 << DIGITS) - 1)
#define QUIET ((WORD)1 << (DIGITS - 1))
#define ENDLESS ((TOP - 1) & ~FRACTION)

static WORD N(bits)(TYPE x)
{
	return ((union { TYPE f; WORD i; }){ x }).i;
}

static TYPE N(value)(WORD i)
{
	return ((union { WORD i; TYPE f; }){ i }).f;
}

int N(__issignaling)(TYPE x)
{
	WORD i = N(bits)(x) & ~TOP;
	return i > ENDLESS && !(i & QUIET);
}

int N(__iseqsig)(TYPE x, TYPE y)
{
	return x == y;
}

TYPE N(nextup)(TYPE x)
{
	return x == 0 ? N(value)(1) : x != x ? x + x : N(nextafter)(x, (TYPE)INFINITY);
}

TYPE N(nextdown)(TYPE x)
{
	return -N(nextup)(-x);
}

long N(llogb)(TYPE x)
{
	int e = N(ilogb)(x);
	return e == INT32_MAX ? __LONG_MAX__ : x == 0 || x != x ? FP_LLOGB0 : e;
}

// A signalling NaN becomes the quiet one of the same payload.
static WORD N(quiet)(WORD i)
{
	return (i & ~TOP) > ENDLESS ? i | QUIET : i;
}

int N(canonicalize)(TYPE *to, const TYPE *x)
{
	WORD i;
	__builtin_memcpy(&i, x, sizeof i);
	i = N(quiet)(i);
	__builtin_memcpy(to, &i, sizeof i);
	return 0;
}

static int N(ordered)(WORD x, WORD y)
{
	// Below zero the larger number of bits is the smaller value.
	if (x & TOP) return y & TOP ? x >= y : 1;
	return y & TOP ? 0 : x <= y;
}

int N(totalorder)(const TYPE *x, const TYPE *y)
{
	WORD i, j;
	__builtin_memcpy(&i, x, sizeof i);
	__builtin_memcpy(&j, y, sizeof j);
	return N(ordered)(i, j);
}

int N(totalordermag)(const TYPE *x, const TYPE *y)
{
	WORD i, j;
	__builtin_memcpy(&i, x, sizeof i);
	__builtin_memcpy(&j, y, sizeof j);
	return (i & ~TOP) <= (j & ~TOP);
}

TYPE N(getpayload)(const TYPE *x)
{
	WORD i;
	__builtin_memcpy(&i, x, sizeof i);
	return (i & ~TOP) > ENDLESS ? (TYPE)(i & (QUIET - 1)) : -1;
}

static int N(payload)(TYPE *to, TYPE x, WORD with)
{
	int fits = x >= 0 && x < (TYPE)QUIET && N(floor)(x) == x && !(x == 0 && (__builtin_signbit(x) || !with));
	WORD i = fits ? ENDLESS | with | (WORD)x : 0;
	__builtin_memcpy(to, &i, sizeof i);
	return !fits;
}

int N(setpayload)(TYPE *to, TYPE x) { return N(payload)(to, x, QUIET); }
int N(setpayloadsig)(TYPE *to, TYPE x) { return N(payload)(to, x, 0); }

// fmax and fmin where the magnitudes are the same.
TYPE N(fmaxmag)(TYPE x, TYPE y)
{
	TYPE a = N(fabs)(x), b = N(fabs)(y);
	return a > b ? x : a < b ? y : N(fmax)(x, y);
}

TYPE N(fminmag)(TYPE x, TYPE y)
{
	TYPE a = N(fabs)(x), b = N(fabs)(y);
	return a < b ? x : a > b ? y : N(fmin)(x, y);
}

// These answer a NaN for one, and put -0 below 0; the _num ones answer the number.
TYPE N(fmaximum)(TYPE x, TYPE y)
{
	return x > y ? x : x < y ? y : x == y ? (__builtin_signbit(x) ? y : x) : x + y;
}

TYPE N(fminimum)(TYPE x, TYPE y)
{
	return x < y ? x : x > y ? y : x == y ? (__builtin_signbit(x) ? x : y) : x + y;
}

TYPE N(fmaximum_num)(TYPE x, TYPE y)
{
	return x != x && y == y ? y : y != y && x == x ? x : N(fmaximum)(x, y);
}

TYPE N(fminimum_num)(TYPE x, TYPE y)
{
	return x != x && y == y ? y : y != y && x == x ? x : N(fminimum)(x, y);
}

TYPE N(fmaximum_mag)(TYPE x, TYPE y)
{
	TYPE a = N(fabs)(x), b = N(fabs)(y);
	return a > b ? x : a < b ? y : N(fmaximum)(x, y);
}

TYPE N(fminimum_mag)(TYPE x, TYPE y)
{
	TYPE a = N(fabs)(x), b = N(fabs)(y);
	return a < b ? x : a > b ? y : N(fminimum)(x, y);
}

TYPE N(fmaximum_mag_num)(TYPE x, TYPE y)
{
	return x != x && y == y ? y : y != y && x == x ? x : N(fmaximum_mag)(x, y);
}

TYPE N(fminimum_mag_num)(TYPE x, TYPE y)
{
	return x != x && y == y ? y : y != y && x == x ? x : N(fminimum_mag)(x, y);
}

#undef TOP
#undef FRACTION
#undef QUIET
#undef ENDLESS
#undef TYPE
#undef WORD
#undef DIGITS
#undef N
