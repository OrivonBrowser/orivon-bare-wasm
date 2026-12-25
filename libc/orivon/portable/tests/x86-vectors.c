// native: -msse4.2 -maes -mpclmul -mavx2 -mfma -mbmi -mlzcnt -mpopcnt
// wasm: --config=%/x86-avx2.cfg
// x86 vector code as programs write it: what each family computes, and what a processor is asked.
#include <cpuid.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <x86intrin.h>

static void show(const char *what, const void *data, int size) {
  const unsigned char *byte = data;
  printf("%-10s ", what);
  for (int i = 0; i < size; i++) printf("%02x", byte[i]);
  putchar('\n');
}
#define SHOW(what, value) do { __typeof__(value) v_ = (value); show(what, &v_, sizeof v_); } while (0)

int main(void) {
  unsigned char bytes[64];
  for (int i = 0; i < 64; i++) bytes[i] = i * 37 + 11;
  __m128i a = _mm_loadu_si128((const __m128i *)bytes), b = _mm_loadu_si128((const __m128i *)(bytes + 16));
  __m128 f = _mm_setr_ps(1.5f, -2.5f, 3.5f, -4.5f), g = _mm_setr_ps(0.5f, 4.0f, -1.0f, 8.0f);
  __m128d d = _mm_setr_pd(2.0, -7.25);
  SHOW("sse-add", _mm_add_ps(f, g));
  SHOW("sse-div", _mm_div_ps(f, g));
  printf("sse-mask   %d %d\n", _mm_movemask_ps(f), _mm_cvtss_si32(f));
  SHOW("sse2-add", _mm_add_epi8(a, b));
  SHOW("sse2-mul", _mm_mul_epu32(a, b));
  SHOW("sse2-sad", _mm_sad_epu8(a, b));
  SHOW("sse2-sqrt", _mm_sqrt_pd(_mm_mul_pd(d, d)));
  printf("sse2-mask  %d\n", _mm_movemask_epi8(_mm_cmpgt_epi8(a, b)));
  SHOW("sse3", _mm_hadd_ps(f, g));
  SHOW("ssse3", _mm_shuffle_epi8(a, b));
  SHOW("ssse3-align", _mm_alignr_epi8(a, b, 5));
  SHOW("sse41", _mm_blendv_epi8(a, b, _mm_cmpgt_epi8(a, b)));
  SHOW("sse41-mul", _mm_mullo_epi32(a, b));
  SHOW("sse41-round", _mm_round_ps(f, _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC));
  SHOW("sse42", _mm_cmpgt_epi64(a, b));
  uint32_t crc = ~0u;
  for (int i = 0; i + 8 <= 64; i += 8) { uint64_t word; memcpy(&word, bytes + i, 8); crc = _mm_crc32_u64(crc, word); }
  crc = _mm_crc32_u8(_mm_crc32_u16(_mm_crc32_u32(crc, 7), 9), 3);
  printf("crc32c     %08x\n", crc);
  printf("counts     %d %u %u\n", _mm_popcnt_u32(0xf0f0f0f0u), _tzcnt_u32(64), _lzcnt_u32(64));
  __m128i key = _mm_loadu_si128((const __m128i *)(bytes + 32));
  SHOW("aes-enc", _mm_aesenc_si128(a, key));
  SHOW("aes-last", _mm_aesenclast_si128(a, key));
  SHOW("aes-dec", _mm_aesdec_si128(a, key));
  SHOW("aes-dlast", _mm_aesdeclast_si128(a, key));
  SHOW("aes-imc", _mm_aesimc_si128(a));
  SHOW("aes-key", _mm_aeskeygenassist_si128(a, 0x1b));
  SHOW("clmul", _mm_clmulepi64_si128(a, b, 0x10));
  __m256i x = _mm256_loadu_si256((const __m256i *)bytes), y = _mm256_loadu_si256((const __m256i *)(bytes + 32));
  __m256 p = _mm256_set_m128(f, g), q = _mm256_set_m128(g, f);
  SHOW("avx-mul", _mm256_mul_ps(p, q));
  SHOW("avx2-add", _mm256_add_epi16(x, y));
  SHOW("avx2-shuf", _mm256_shuffle_epi8(x, y));
  SHOW("avx2-perm", _mm256_permute4x64_epi64(x, 0x1b));
  printf("avx2-mask  %d\n", _mm256_movemask_epi8(_mm256_cmpeq_epi8(x, x)));
  SHOW("fma", _mm256_fmadd_ps(p, q, p));
  void *aligned = _mm_malloc(64, 32);
  printf("malloc     %d\n", (int)((uintptr_t)aligned % 32));
  _mm_free(aligned);
  unsigned long long before = __rdtsc();
  _mm_pause();
  __builtin_ia32_pause();
  for (volatile int i = 0; i < 100000; i++) {}
  printf("rdtsc      %s\n", __rdtsc() > before ? "rises" : "STANDS");
  return 0;
}
