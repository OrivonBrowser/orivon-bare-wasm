/* What glibc's <math.h> has beyond musl's: the calls of C23, and the older names. <math.h> includes it after its own. */
#ifdef _GNU_SOURCE
#define M_Ef 2.7182818284590452354f
#define M_LOG2Ef 1.4426950408889634074f
#define M_LOG10Ef 0.43429448190325182765f
#define M_LN2f 0.69314718055994530942f
#define M_LN10f 2.30258509299404568402f
#define M_PIf 3.14159265358979323846f
#define M_PI_2f 1.57079632679489661923f
#define M_PI_4f 0.78539816339744830962f
#define M_1_PIf 0.31830988618379067154f
#define M_2_PIf 0.63661977236758134308f
#define M_2_SQRTPIf 1.12837916709551257390f
#define M_SQRT2f 1.41421356237309504880f
#define M_SQRT1_2f 0.70710678118654752440f
#define M_El 2.718281828459045235360287471352662498L
#define M_LOG2El 1.442695040888963407359924681001892137L
#define M_LOG10El 0.434294481903251827651128918916605082L
#define M_LN2l 0.693147180559945309417232121458176568L
#define M_LN10l 2.302585092994045684017991454684364208L
#define M_PIl 3.141592653589793238462643383279502884L
#define M_PI_2l 1.570796326794896619231321691639751442L
#define M_PI_4l 0.785398163397448309615660845819875721L
#define M_1_PIl 0.318309886183790671537767526745028724L
#define M_2_PIl 0.636619772367581343075535053490057448L
#define M_2_SQRTPIl 1.128379167095512573896158903121545172L
#define M_SQRT2l 1.414213562373095048801688724209698079L
#define M_SQRT1_2l 0.707106781186547524400844362104849039L

#define SNANF (__builtin_nansf(""))
#define SNAN (__builtin_nans(""))
#define SNANL (__builtin_nansl(""))
#define FP_LLOGB0 (-__LONG_MAX__ - 1)
#define FP_LLOGBNAN (-__LONG_MAX__ - 1)

#define __ORIVON_MATHS(type, f) \
	type roundeven##f(type); \
	type nextup##f(type); \
	type nextdown##f(type); \
	long llogb##f(type); \
	int canonicalize##f(type *, const type *); \
	int totalorder##f(const type *, const type *); \
	int totalordermag##f(const type *, const type *); \
	type getpayload##f(const type *); \
	int setpayload##f(type *, type); \
	int setpayloadsig##f(type *, type); \
	type fmaxmag##f(type, type); \
	type fminmag##f(type, type); \
	type fmaximum##f(type, type); \
	type fminimum##f(type, type); \
	type fmaximum_num##f(type, type); \
	type fminimum_num##f(type, type); \
	type fmaximum_mag##f(type, type); \
	type fminimum_mag##f(type, type); \
	type fmaximum_mag_num##f(type, type); \
	type fminimum_mag_num##f(type, type); \
	int __issignaling##f(type); \
	int __iseqsig##f(type, type);
__ORIVON_MATHS(double, )
__ORIVON_MATHS(float, f)
__ORIVON_MATHS(long double, l)
#undef __ORIVON_MATHS

/* Every value of these formats is canonical. */
#define iscanonical(x) ((void)(__typeof__(x))(x), 1)
#define issubnormal(x) (fpclassify(x) == FP_SUBNORMAL)
#ifdef __cplusplus
extern "C++" {
inline int issignaling(float x) { return __issignalingf(x); }
inline int issignaling(double x) { return __issignaling(x); }
inline int issignaling(long double x) { return __issignalingl(x); }
template <class __T> inline bool iszero(__T x) { return x == 0; }
inline int iseqsig(float x, float y) { return __iseqsigf(x, y); }
inline int iseqsig(double x, double y) { return __iseqsig(x, y); }
inline int iseqsig(long double x, long double y) { return __iseqsigl(x, y); }
}
#else
#define issignaling(x) _Generic((x), float: __issignalingf, long double: __issignalingl, default: __issignaling)(x)
#define iszero(x) ((x) == 0)
#define iseqsig(x, y) _Generic((x) + (y), float: __iseqsigf, long double: __iseqsigl, default: __iseqsig)(x, y)
#endif
#endif

#if defined(_GNU_SOURCE) || defined(_BSD_SOURCE)
/* C++ has isnan and isinf of its own; these are C's names for one type. */
int isnanf(float);
int isnanl(long double);
int isinff(float);
int isinfl(long double);
float gammaf(float);
double gamma(double);
long double gammal(long double);
long double scalbl(long double, long double);
long double significandl(long double);
#endif
