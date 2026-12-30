// native: -mavx2 -mfma
// wasm: --config=%/x86-avx2.cfg
// AVX, AVX2 and FMA answer as the processor does, with NaN, overflow and lanes crossed.
// covers: l:1
#include <immintrin.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static void show(const char *w, __m256i v) { uint32_t a[8]; _mm256_storeu_si256((void *)a, v); printf("%-10s", w); for (int i = 0; i < 8; i++) printf(" %08x", a[i]); puts(""); }
// The sign of a NaN that an operation made is the processor's: Intel's set it, ARM's do not, and WebAssembly leaves it open.
static void showf(const char *w, __m256 v) { float f[8]; _mm256_storeu_ps(f, v); for (int i = 0; i < 8; i++) if (isnan(f[i])) f[i] = fabsf(f[i]); show(w, _mm256_loadu_si256((const void *)f)); }
static void showd(const char *w, __m256d v) { double f[4]; _mm256_storeu_pd(f, v); for (int i = 0; i < 4; i++) if (isnan(f[i])) f[i] = fabs(f[i]); show(w, _mm256_loadu_si256((const void *)f)); }

int main(void) {
  volatile float z = 0.0f, o = 1.0f;
  __m256 a = _mm256_set_ps(z / z, 3e9f, -3e9f, 2.5f, -2.5f, 1.5f, -0.0f, 7.25f), b = _mm256_set_ps(o, -o, z, -2.5f, 2.5f, -1.5f, 0.0f, 3.0f);
  __m256i x = _mm256_setr_epi32(1, -2, 3, 0x7fffffff, 0x80000000, 6, -7, 8), y = _mm256_setr_epi32(8, 7, -6, 1, -1, 3, 2, -1);
  showf("add", _mm256_add_ps(a, b)); showf("min", _mm256_min_ps(a, b)); showf("max", _mm256_max_ps(b, a)); showf("fma", _mm256_fmadd_ps(b, b, b)); showf("fnma", _mm256_fnmadd_ps(b, b, b)); showf("fmsubadd", _mm256_fmsubadd_ps(b, b, b));
  show("cvt", _mm256_cvtps_epi32(a)); show("cvtt", _mm256_cvttps_epi32(a)); showf("cvtepi", _mm256_cvtepi32_ps(y));
  show("cmp", _mm256_castps_si256(_mm256_cmp_ps(a, b, _CMP_LT_OQ))); show("cmpu", _mm256_castps_si256(_mm256_cmp_ps(a, b, _CMP_NEQ_UQ))); show("cmpo", _mm256_castps_si256(_mm256_cmp_ps(a, b, _CMP_NGE_UQ)));
  printf("movemask %d %d %d\n", _mm256_movemask_ps(a) & 0x7f, _mm256_movemask_epi8(x), _mm256_testz_si256(x, y));
  show("addx", _mm256_add_epi32(x, y)); show("adds16", _mm256_adds_epi16(x, y)); show("packs", _mm256_packs_epi32(x, y)); show("packus", _mm256_packus_epi16(x, y)); show("unpacklo", _mm256_unpacklo_epi32(x, y)); show("shufb", _mm256_shuffle_epi8(x, y)); show("perm8x32", _mm256_permutevar8x32_epi32(x, y)); show("perm4x64", _mm256_permute4x64_epi64(x, 0x1b)); show("perm128", _mm256_permute2x128_si256(x, y, 0x31)); show("perm128z", _mm256_permute2x128_si256(x, y, 0x88));
  show("sllv", _mm256_sllv_epi32(x, y)); show("srav", _mm256_srav_epi32(x, y)); show("srlv", _mm256_srlv_epi32(x, _mm256_set1_epi32(33))); show("alignr", _mm256_alignr_epi8(x, y, 5)); show("maddubs", _mm256_maddubs_epi16(x, y)); show("sad", _mm256_sad_epu8(x, y)); show("blend", _mm256_blend_epi32(x, y, 0xa5)); show("cvtepu8", _mm256_cvtepu8_epi16(_mm256_castsi256_si128(x))); show("bsrli", _mm256_bsrli_epi128(x, 7)); show("insert", _mm256_inserti128_si256(x, _mm256_extracti128_si256(y, 1), 0));
  int table[16]; for (int i = 0; i < 16; i++) table[i] = i * 11;
  show("gather", _mm256_i32gather_epi32(table, _mm256_setr_epi32(15, 0, 3, 3, 7, 1, 2, 9), 4));
  int *edge = malloc(32); for (int i = 0; i < 8; i++) edge[i] = i + 1;
  show("maskload", _mm256_maskload_epi32(edge + 4, _mm256_setr_epi32(-1, -1, -1, -1, 0, 0, 0, 0)));
  int out[8] = {9, 9, 9, 9, 9, 9, 9, 9}; _mm256_maskstore_epi32(out, _mm256_setr_epi32(-1, 0, -1, 0, -1, 0, -1, 0), x); printf("maskstore %d %d %d %d %d\n", out[0], out[1], out[2], out[3], out[4]);
  __m256d d = _mm256_set_pd(NAN, 1e300, -2.5, 3.5); showd("sqrtd", _mm256_sqrt_pd(_mm256_set_pd(4, 9, 16, 25))); show("cvtpd", _mm256_castsi128_si256(_mm256_cvtpd_epi32(d))); showd("roundd", _mm256_round_pd(d, _MM_FROUND_TO_ZERO | _MM_FROUND_NO_EXC)); showf("hadd", _mm256_hadd_ps(b, b)); showf("broadcast", _mm256_broadcast_ss((const float *)table));
  _mm256_zeroupper();
  return 0;
}
