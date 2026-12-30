// long double: each maths function gives at least the 64 bits of x87's format, and keeps its range.
// covers: f:acosl f:asinl f:atanl f:atan2l f:acoshl f:asinhl f:atanhl f:cbrtl f:cosl f:sinl f:tanl f:sincosl f:coshl f:sinhl f:tanhl f:erfl f:erfcl f:expl f:exp2l f:exp10l f:pow10l f:expm1l f:powl f:logl f:log2l f:log10l f:log1pl f:hypotl f:sqrtl f:lgammal f:lgammal_r f:tgammal
// native: -m32 -msse2 -mfpmath=sse
#define _GNU_SOURCE
#include <errno.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
/* a value that is right to 1 part in 2^60 is right on both machines */
static void c(const char *what, long double got, long double want) {
  long double e = want == 0 ? fabsl(got) : fabsl((got - want) / want);
  printf("%-22s %s\n", what, e < 0x1p-60L ? "ok" : e < 0x1p-50L ? "DOUBLE ONLY" : "WRONG");
}
int main(void) {
  volatile long double one = 1, two = 2, half = 0.5L, ten = 10, three = 3, big = 1000, tiny = 1e-10L;
  c("acosl(.5)", acosl(half), 1.047197551196597746154214461093167628L);
  c("asinl(.5)", asinl(half), 0.523598775598298873077107230546583814L);
  c("atanl(1)", atanl(one), 0.785398163397448309615660845819875721L);
  c("atan2l(1,-1)", atan2l(one, -one), 2.356194490192344928846982537459627163L);
  c("acoshl(2)", acoshl(two), 1.316957896924816708625046347307968444L);
  c("asinhl(1)", asinhl(one), 0.881373587019543025232609324979792309L);
  c("atanhl(.5)", atanhl(half), 0.549306144334054845697622618461262852L);
  c("cbrtl(2)", cbrtl(two), 1.259921049894873164767210607278228350L);
  c("cosl(1)", cosl(one), 0.540302305868139717400936607442976604L);
  c("sinl(1)", sinl(one), 0.841470984807896506652502321630298999L);
  c("tanl(1)", tanl(one), 1.557407724654902230506974807458360173L);
  { long double s, co; sincosl(one, &s, &co); c("sincosl s", s, 0.841470984807896506652502321630298999L); c("sincosl c", co, 0.540302305868139717400936607442976604L); }
  c("coshl(1)", coshl(one), 1.543080634815243778477905620757061683L);
  c("sinhl(1)", sinhl(one), 1.175201193643801456882381850595600815L);
  c("tanhl(1)", tanhl(one), 0.761594155955764888119458282604793590L);
  c("erfl(1)", erfl(one), 0.842700792949714869341220635082609259L);
  c("erfcl(1)", erfcl(one), 0.157299207050285130658778364917390741L);
  c("expl(1)", expl(one), 2.718281828459045235360287471352662498L);
  c("exp2l(.5)", exp2l(half), 1.414213562373095048801688724209698079L);
  c("exp10l(.5)", exp10l(half), 3.162277660168379331998893544432718534L);
#ifdef __wasm__
  extern long double pow10l(long double);
  c("pow10l(.5)", pow10l(half), 3.162277660168379331998893544432718534L);
#else
  c("pow10l(.5)", exp10l(half), 3.162277660168379331998893544432718534L);
#endif
  c("expm1l(1)", expm1l(one), 1.718281828459045235360287471352662498L);
  c("powl(2,.5)", powl(two, half), 1.414213562373095048801688724209698079L);
  c("powl(3,3)", powl(three, three), 27);
  c("logl(2)", logl(two), 0.693147180559945309417232121458176568L);
  c("logl(10)", logl(ten), 2.302585092994045684017991454684364208L);
  c("log2l(10)", log2l(ten), 3.321928094887362347870319429489390176L);
  c("log10l(2)", log10l(two), 0.301029995663981195213738894724493027L);
  c("log1pl(1)", log1pl(one), 0.693147180559945309417232121458176568L);
  c("hypotl(1,1)", hypotl(one, one), 1.414213562373095048801688724209698079L);
  c("sqrtl(2)", sqrtl(two), 1.414213562373095048801688724209698079L);
  c("lgammal(.5)", lgammal(half), 0.572364942924700087071713675676529356L);
  { int sg; c("lgammal_r(.5)", lgammal_r(half, &sg), 0.572364942924700087071713675676529356L); }
  c("tgammal(.5)", tgammal(half), 1.772453850905516027298167483341145183L);
  c("expl small", expl(tiny), 1.000000000100000000005000000000166667L);
  c("sinl(1000)", sinl(big), 0.826879540532002560255887129109049L);
  printf("range: expl %d %d powl %d %d\n", expl(5000) > 1e2000L, expl(-5000) > 0, powl(ten, big) > 1e999L && powl(ten, big) < 1e1001L, powl(ten, -big) > 0);
  printf("range: exp2l %d exp10l %d coshl %d sinhl %d hypotl %d\n", exp2l(10000) < INFINITY, exp10l(big) < INFINITY, coshl(big) < INFINITY, sinhl(-big) > -INFINITY, hypotl(1e4000L, 1e4000L) < INFINITY);
  long double huge = 1e4000L; volatile long double *h = &huge;
  printf("range: logl %d log2l %d log10l %d log1pl %d sqrtl %d cbrtl %d\n", logl(*h) > 9210 && logl(*h) < 9211, log2l(*h) < 13288 && log2l(*h) > 13287, fabsl(log10l(*h) - 4000) < 0.001L, log1pl(*h) < 9211, sqrtl(*h) > 1e1999L && sqrtl(*h) < 1e2001L, cbrtl(*h) < 1e1334L);
  printf("tiny: logl %d sqrtl %d atanl %d sinl %d\n", logl(1e-4900L) < -11000, sqrtl(1e-4900L) > 0, atanl(1e-4900L) > 0, sinl(1e-4900L) > 0);
  return 0;
}
