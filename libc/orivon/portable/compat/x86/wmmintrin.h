/* <wmmintrin.h> over WebAssembly vectors: AES rounds and carry-less multiply, computed by SIMDe (MIT, ../simde/COPYING).
 * They are done in software, many times slower than the instructions of a processor, and not in constant time. */
#ifndef ORIVON_COMPAT_WMMINTRIN_H
#define ORIVON_COMPAT_WMMINTRIN_H
#include <emmintrin.h>
/* SIMDe would take the __SSE*__ macros to mean a real x86 and use its builtins. */
#define SIMDE_X86_MMX_NO_NATIVE
#define SIMDE_X86_SSE_NO_NATIVE
#define SIMDE_X86_SSE2_NO_NATIVE
#define SIMDE_X86_SSE3_NO_NATIVE
#define SIMDE_X86_SSSE3_NO_NATIVE
#define SIMDE_X86_SSE4_1_NO_NATIVE
#define SIMDE_X86_AES_NO_NATIVE
#define SIMDE_X86_PCLMUL_NO_NATIVE
#include "../simde/x86/aes.h"
#include "../simde/x86/clmul.h"
#define _mm_aesenc_si128(a, k) simde_mm_aesenc_si128((a), (k))
#define _mm_aesenclast_si128(a, k) simde_mm_aesenclast_si128((a), (k))
#define _mm_aesdec_si128(a, k) simde_mm_aesdec_si128((a), (k))
#define _mm_aesdeclast_si128(a, k) simde_mm_aesdeclast_si128((a), (k))
#define _mm_aesimc_si128(a) simde_mm_aesimc_si128((a))
/* SIMDe has none. The last round with a zero key is SubBytes after ShiftRows: the shuffle puts the two words back and rotates them. */
static __inline__ __m128i __attribute__((__always_inline__, __unused__)) _mm_aeskeygenassist_si128(__m128i a, const int round) {
  __m128i s = simde_mm_aesenclast_si128(a, _mm_setzero_si128());
  __m128i words = wasm_i8x16_shuffle(s, s, 4, 1, 14, 11, 1, 14, 11, 4, 12, 9, 6, 3, 9, 6, 3, 12);
  return _mm_xor_si128(words, _mm_set_epi32(round & 0xff, 0, round & 0xff, 0));
}
#define _mm_clmulepi64_si128(a, b, i) simde_mm_clmulepi64_si128((a), (b), (i))
#endif
