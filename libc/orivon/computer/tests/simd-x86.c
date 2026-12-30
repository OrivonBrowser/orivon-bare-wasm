// flags:
// native: -msse4.2 -maes -mpclmul -mpopcnt
// wasm: --config=%/x86.cfg
// x86 vector code built with the one flag answers as the processor does, at the edges too: NaN, overflow, saturation, shifts.
// covers: l:1
#include <immintrin.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void show(const char *w, __m128i v) { uint32_t a[4]; _mm_storeu_si128((void *)a, v); printf("%-12s %08x %08x %08x %08x\n", w, a[0], a[1], a[2], a[3]); }
// The sign of a NaN that an operation made is the processor's: Intel's set it, ARM's do not, and WebAssembly leaves it open.
static void showf(const char *w, __m128 v) { float f[4]; _mm_storeu_ps(f, v); for (int i = 0; i < 4; i++) if (isnan(f[i])) f[i] = fabsf(f[i]); show(w, _mm_loadu_si128((const void *)f)); }
static void showd(const char *w, __m128d v) { double f[2]; _mm_storeu_pd(f, v); for (int i = 0; i < 2; i++) if (isnan(f[i])) f[i] = fabs(f[i]); show(w, _mm_loadu_si128((const void *)f)); }

int main(void) {
  volatile float zero = 0.0f, inf = INFINITY, big = 3e9f, neg = -1.0f, tiny = 1e-40f;
  volatile double dz = 0.0, dbig = 1e300;
  __m128 a = _mm_set_ps(zero / zero, big, -big, 2.5f), b = _mm_set_ps(1.0f, neg, zero, -2.5f);
  show("cvtps", _mm_cvtps_epi32(a)); show("cvttps", _mm_cvttps_epi32(a));
  show("cvtpd", _mm_cvtpd_epi32(_mm_set_pd(dbig, 2.5))); show("cvttpd", _mm_cvttpd_epi32(_mm_set_pd(-dbig, -2.5)));
  printf("cvtsi %d %d %lld\n", _mm_cvtss_si32(_mm_set_ss(big)), _mm_cvttsd_si32(_mm_set_sd(dz / dz)), (long long)_mm_cvttss_si64(_mm_set_ss(inf)));
  showf("min", _mm_min_ps(a, b)); showf("min-r", _mm_min_ps(b, a)); showf("max", _mm_max_ps(a, b)); showf("max-r", _mm_max_ps(b, a));
  showf("min-zero", _mm_min_ps(_mm_set1_ps(0.0f), _mm_set1_ps(-0.0f))); showf("max-zero", _mm_max_ps(_mm_set1_ps(-0.0f), _mm_set1_ps(0.0f)));
  showf("0/0", _mm_div_ps(_mm_set1_ps(zero), _mm_set1_ps(zero))); showf("sqrt-1", _mm_sqrt_ps(_mm_set1_ps(neg))); showf("inf-inf", _mm_sub_ps(_mm_set1_ps(inf), _mm_set1_ps(inf)));
  showd("0/0d", _mm_div_pd(_mm_set1_pd(dz), _mm_set1_pd(dz)));
  showf("nan+1", _mm_add_ps(_mm_castsi128_ps(_mm_set1_epi32(0x7fc01234)), _mm_set1_ps(1.0f)));
  printf("scalar %08x %d\n", (unsigned)0, isnan(zero / zero));
  float sn = zero / zero; uint32_t bits; memcpy(&bits, &sn, 4); printf("scalar 0/0 %08x\n", bits & 0x7fffffff);
  showf("denormal", _mm_mul_ps(_mm_set1_ps(tiny), _mm_set1_ps(2.0f)));
  show("cmpunord", _mm_castps_si128(_mm_cmpunord_ps(a, b))); show("cmpnlt", _mm_castps_si128(_mm_cmpnlt_ps(a, b)));
  printf("movemask %d %d comi %d %d\n", _mm_movemask_ps(a) & 7, _mm_movemask_epi8(_mm_set1_epi8(-1)), _mm_comilt_ss(a, b), _mm_ucomieq_ss(_mm_set_ss(zero / zero), b));
  __m128i x = _mm_set_epi32(0x80000000, 0x7fffffff, -2, 0x01020304), y = _mm_set_epi32(-1, 1, 0x7fffffff, 0x80808080);
  show("adds8", _mm_adds_epi8(x, y)); show("subs16", _mm_subs_epi16(x, y)); show("packs32", _mm_packs_epi32(x, y)); show("packus16", _mm_packus_epi16(x, y));
  show("madd", _mm_madd_epi16(_mm_set1_epi16(-32768), _mm_set1_epi16(-32768))); show("maddubs", _mm_maddubs_epi16(_mm_set1_epi8(-1), _mm_set1_epi8(127))); show("mulhrs", _mm_mulhrs_epi16(_mm_set1_epi16(-32768), _mm_set1_epi16(-32768)));
  show("sll32", _mm_sll_epi32(x, _mm_cvtsi32_si128(32))); show("sll31", _mm_slli_epi32(x, 31)); show("sra99", _mm_sra_epi32(x, _mm_cvtsi32_si128(99))); show("srl16", _mm_srli_epi16(x, 17)); show("bytes", _mm_slli_si128(x, 5)); show("alignr", _mm_alignr_epi8(x, y, 19));
  show("shufb", _mm_shuffle_epi8(x, _mm_set_epi32(0x80808080, 0x0f0e0d0c, 0x13121110, 0x000102ff)));
  show("abs", _mm_abs_epi32(x)); show("sign", _mm_sign_epi32(x, y)); show("mins", _mm_min_epi32(x, y)); show("minu", _mm_min_epu32(x, y)); show("minpos", _mm_minpos_epu16(x));
  show("blendv", _mm_blendv_epi8(x, y, y)); show("mpsad", _mm_mpsadbw_epu8(x, y, 5)); show("sad", _mm_sad_epu8(x, y)); show("phsubsw", _mm_hsubs_epi16(x, y)); show("cmpgt64", _mm_cmpgt_epi64(x, y)); show("mul32", _mm_mul_epi32(x, y)); show("mulu", _mm_mul_epu32(x, y));
  showf("round", _mm_round_ps(_mm_set_ps(-2.5f, -1.5f, 1.5f, 2.5f), _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC)); showf("floor", _mm_floor_ps(_mm_set_ps(-2.5f, -0.5f, 0.5f, 2.5f))); showf("dp", _mm_dp_ps(a, b, 0x71)); printf("rcp near %d\n", fabsf(_mm_cvtss_f32(_mm_rcp_ps(_mm_set1_ps(2.0f))) - 0.5f) < 0.001f); showf("hadd", _mm_hadd_ps(b, b)); showf("addsub", _mm_addsub_ps(b, b));
  {
    const char *h = "the quick brown fox jumps over the lazy dog", *set = "aeiou\0\0\0\0\0\0\0\0\0\0\0";
    __m128i s1 = _mm_loadu_si128((const void *)set), s2 = _mm_loadu_si128((const void *)h), nul = _mm_loadu_si128((const void *)"ab\0cd\0\0\0\0\0\0\0\0\0\0\0");
    __m128i rg = _mm_loadu_si128((const void *)"az09\0\0\0\0\0\0\0\0\0\0\0\0");
#define M(name, m) printf("%s %d %d %d %d %d %d\n", name, _mm_cmpistri(s1, s2, m), _mm_cmpistri(rg, s2, m), _mm_cmpistri(nul, s2, m), _mm_cmpistrc(s1, nul, m), _mm_cmpistro(nul, nul, m), _mm_cmpistra(s1, s2, m)); printf("%s s z %d %d e %d %d %d %d %d\n", name, _mm_cmpistrs(nul, s2, m), _mm_cmpistrz(s1, nul, m), _mm_cmpestri(s1, 5, s2, 16, m), _mm_cmpestri(s1, -3, s2, 9, m), _mm_cmpestrc(s1, 0, s2, 0, m), _mm_cmpestra(s1, 5, s2, 16, m), _mm_cmpestrz(s1, 20, s2, 7, m)); show(name, _mm_cmpistrm(s1, s2, m)); show(name, _mm_cmpestrm(rg, 4, s2, 14, m))
    M("any", _SIDD_CMP_EQUAL_ANY); M("any-msb-neg", _SIDD_CMP_EQUAL_ANY | _SIDD_NEGATIVE_POLARITY | _SIDD_MOST_SIGNIFICANT);
    M("ranges", _SIDD_CMP_RANGES | _SIDD_UNIT_MASK); M("each", _SIDD_CMP_EQUAL_EACH | _SIDD_MASKED_NEGATIVE_POLARITY);
    M("ordered", _SIDD_CMP_EQUAL_ORDERED); M("words-sorted", _SIDD_UWORD_OPS | _SIDD_CMP_RANGES); M("sbytes-each", _SIDD_SBYTE_OPS | _SIDD_CMP_EQUAL_EACH | _SIDD_UNIT_MASK); M("swords-ord", _SIDD_SWORD_OPS | _SIDD_CMP_EQUAL_ORDERED | _SIDD_MOST_SIGNIFICANT);
  }
  show("cmpistri", _mm_set1_epi32(_mm_cmpistri(_mm_loadu_si128((const void *)"world\0\0\0\0\0\0\0\0\0\0"), _mm_loadu_si128((const void *)"hello world\0\0\0\0\0"), _SIDD_CMP_EQUAL_ORDERED)));
  printf("crc %08x popcnt %d\n", _mm_crc32_u32(0xffffffffu, 0x12345678u), _mm_popcnt_u32(0xf0f0f0f1u));
  show("aes", _mm_aesenc_si128(x, y)); show("clmul", _mm_clmulepi64_si128(x, y, 0x10));
  // Setting flush-to-zero is taken: WebAssembly keeps denormals, so nothing more is asked of it.
  unsigned ftz = _MM_GET_FLUSH_ZERO_MODE(); _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON); _MM_SET_FLUSH_ZERO_MODE(ftz);
  return 0;
}
