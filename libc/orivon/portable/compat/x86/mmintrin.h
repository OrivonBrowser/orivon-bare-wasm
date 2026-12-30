/* <mmintrin.h>: the MMX intrinsics on 64-bit values, in plain vector code. Emscripten's headers have none, and programs include this
   one for SSE2 too. __m64 is the type <xmmintrin.h> names. */
#ifndef __ORIVON_MMINTRIN_H
#define __ORIVON_MMINTRIN_H

#include <stdint.h>

typedef float __m64 __attribute__((__vector_size__(8), __aligned__(8)));
typedef signed char __orivon_v8qi __attribute__((__vector_size__(8)));
typedef unsigned char __orivon_v8qu __attribute__((__vector_size__(8)));
typedef short __orivon_v4hi __attribute__((__vector_size__(8)));
typedef unsigned short __orivon_v4hu __attribute__((__vector_size__(8)));
typedef int __orivon_v2si __attribute__((__vector_size__(8)));
typedef unsigned int __orivon_v2su __attribute__((__vector_size__(8)));
typedef long long __orivon_v1di __attribute__((__vector_size__(8)));
typedef unsigned long long __orivon_v1du __attribute__((__vector_size__(8)));

#define __ORIVON_MMX static __inline__ __attribute__((__always_inline__, __nodebug__))

__ORIVON_MMX void _mm_empty(void) {}

__ORIVON_MMX __m64 _mm_setzero_si64(void) { return (__m64)(__orivon_v1di){0}; }
__ORIVON_MMX __m64 _mm_cvtsi32_si64(int __i) { return (__m64)(__orivon_v2si){__i, 0}; }
__ORIVON_MMX int _mm_cvtsi64_si32(__m64 __m) { return ((__orivon_v2si)__m)[0]; }
__ORIVON_MMX __m64 _mm_cvtsi64_m64(long long __i) { return (__m64)(__orivon_v1di){__i}; }
__ORIVON_MMX long long _mm_cvtm64_si64(__m64 __m) { return ((__orivon_v1di)__m)[0]; }

__ORIVON_MMX __m64 _mm_set_pi32(int __e1, int __e0) { return (__m64)(__orivon_v2si){__e0, __e1}; }
__ORIVON_MMX __m64 _mm_set_pi16(short __e3, short __e2, short __e1, short __e0) { return (__m64)(__orivon_v4hi){__e0, __e1, __e2, __e3}; }
__ORIVON_MMX __m64 _mm_set_pi8(char __e7, char __e6, char __e5, char __e4, char __e3, char __e2, char __e1, char __e0) {
  return (__m64)(__orivon_v8qi){__e0, __e1, __e2, __e3, __e4, __e5, __e6, __e7};
}
__ORIVON_MMX __m64 _mm_set1_pi32(int __i) { return _mm_set_pi32(__i, __i); }
__ORIVON_MMX __m64 _mm_set1_pi16(short __w) { return _mm_set_pi16(__w, __w, __w, __w); }
__ORIVON_MMX __m64 _mm_set1_pi8(char __b) { return _mm_set_pi8(__b, __b, __b, __b, __b, __b, __b, __b); }
__ORIVON_MMX __m64 _mm_setr_pi32(int __e0, int __e1) { return _mm_set_pi32(__e1, __e0); }
__ORIVON_MMX __m64 _mm_setr_pi16(short __e0, short __e1, short __e2, short __e3) { return _mm_set_pi16(__e3, __e2, __e1, __e0); }
__ORIVON_MMX __m64 _mm_setr_pi8(char __e0, char __e1, char __e2, char __e3, char __e4, char __e5, char __e6, char __e7) {
  return _mm_set_pi8(__e7, __e6, __e5, __e4, __e3, __e2, __e1, __e0);
}

/* Each lane by itself: __t the lanes' type, __n their number, __e the value of lane i from __x[i] and __y[i]. */
#define __ORIVON_LANES(__name, __t, __n, __e)                                                                                          \
  __ORIVON_MMX __m64 __name(__m64 __a, __m64 __b) {                                                                                    \
    __t __x = (__t)__a, __y = (__t)__b, __r;                                                                                           \
    for (int i = 0; i < __n; i++) __r[i] = (__e);                                                                                      \
    return (__m64)__r;                                                                                                                 \
  }
#define __ORIVON_CLAMP(__v, __lo, __hi) ((__v) < (__lo) ? (__lo) : (__v) > (__hi) ? (__hi) : (__v))

__ORIVON_LANES(_mm_add_pi8, __orivon_v8qu, 8, __x[i] + __y[i])
__ORIVON_LANES(_mm_add_pi16, __orivon_v4hu, 4, __x[i] + __y[i])
__ORIVON_LANES(_mm_add_pi32, __orivon_v2su, 2, __x[i] + __y[i])
__ORIVON_LANES(_mm_add_si64, __orivon_v1du, 1, __x[i] + __y[i])
__ORIVON_LANES(_mm_sub_pi8, __orivon_v8qu, 8, __x[i] - __y[i])
__ORIVON_LANES(_mm_sub_pi16, __orivon_v4hu, 4, __x[i] - __y[i])
__ORIVON_LANES(_mm_sub_pi32, __orivon_v2su, 2, __x[i] - __y[i])
__ORIVON_LANES(_mm_sub_si64, __orivon_v1du, 1, __x[i] - __y[i])
__ORIVON_LANES(_mm_adds_pi8, __orivon_v8qi, 8, __ORIVON_CLAMP(__x[i] + __y[i], -128, 127))
__ORIVON_LANES(_mm_adds_pi16, __orivon_v4hi, 4, __ORIVON_CLAMP(__x[i] + __y[i], -32768, 32767))
__ORIVON_LANES(_mm_adds_pu8, __orivon_v8qu, 8, __ORIVON_CLAMP(__x[i] + __y[i], 0, 255))
__ORIVON_LANES(_mm_adds_pu16, __orivon_v4hu, 4, __ORIVON_CLAMP(__x[i] + __y[i], 0, 65535))
__ORIVON_LANES(_mm_subs_pi8, __orivon_v8qi, 8, __ORIVON_CLAMP(__x[i] - __y[i], -128, 127))
__ORIVON_LANES(_mm_subs_pi16, __orivon_v4hi, 4, __ORIVON_CLAMP(__x[i] - __y[i], -32768, 32767))
__ORIVON_LANES(_mm_subs_pu8, __orivon_v8qu, 8, __ORIVON_CLAMP(__x[i] - __y[i], 0, 255))
__ORIVON_LANES(_mm_subs_pu16, __orivon_v4hu, 4, __ORIVON_CLAMP(__x[i] - __y[i], 0, 65535))
__ORIVON_LANES(_mm_mulhi_pi16, __orivon_v4hi, 4, (__x[i] * __y[i]) >> 16)
__ORIVON_LANES(_mm_mullo_pi16, __orivon_v4hu, 4, (unsigned)__x[i] * __y[i])
__ORIVON_LANES(_mm_and_si64, __orivon_v1du, 1, __x[i] & __y[i])
__ORIVON_LANES(_mm_andnot_si64, __orivon_v1du, 1, ~__x[i] & __y[i])
__ORIVON_LANES(_mm_or_si64, __orivon_v1du, 1, __x[i] | __y[i])
__ORIVON_LANES(_mm_xor_si64, __orivon_v1du, 1, __x[i] ^ __y[i])
__ORIVON_LANES(_mm_cmpeq_pi8, __orivon_v8qi, 8, __x[i] == __y[i] ? -1 : 0)
__ORIVON_LANES(_mm_cmpeq_pi16, __orivon_v4hi, 4, __x[i] == __y[i] ? -1 : 0)
__ORIVON_LANES(_mm_cmpeq_pi32, __orivon_v2si, 2, __x[i] == __y[i] ? -1 : 0)
__ORIVON_LANES(_mm_cmpgt_pi8, __orivon_v8qi, 8, (signed char)__x[i] > (signed char)__y[i] ? -1 : 0)
__ORIVON_LANES(_mm_cmpgt_pi16, __orivon_v4hi, 4, __x[i] > __y[i] ? -1 : 0)
__ORIVON_LANES(_mm_cmpgt_pi32, __orivon_v2si, 2, __x[i] > __y[i] ? -1 : 0)
__ORIVON_LANES(_mm_unpacklo_pi8, __orivon_v8qi, 8, i & 1 ? __y[i / 2] : __x[i / 2])
__ORIVON_LANES(_mm_unpacklo_pi16, __orivon_v4hi, 4, i & 1 ? __y[i / 2] : __x[i / 2])
__ORIVON_LANES(_mm_unpacklo_pi32, __orivon_v2si, 2, i & 1 ? __y[0] : __x[0])
__ORIVON_LANES(_mm_unpackhi_pi8, __orivon_v8qi, 8, i & 1 ? __y[4 + i / 2] : __x[4 + i / 2])
__ORIVON_LANES(_mm_unpackhi_pi16, __orivon_v4hi, 4, i & 1 ? __y[2 + i / 2] : __x[2 + i / 2])
__ORIVON_LANES(_mm_unpackhi_pi32, __orivon_v2si, 2, i & 1 ? __y[1] : __x[1])

__ORIVON_MMX __m64 _mm_madd_pi16(__m64 __a, __m64 __b) {
  __orivon_v4hi __x = (__orivon_v4hi)__a, __y = (__orivon_v4hi)__b;
  __orivon_v2su __r;
  for (int i = 0; i < 2; i++) __r[i] = (unsigned)(__x[2 * i] * __y[2 * i]) + (unsigned)(__x[2 * i + 1] * __y[2 * i + 1]);
  return (__m64)__r;
}

__ORIVON_MMX __m64 _mm_packs_pi16(__m64 __a, __m64 __b) {
  __orivon_v4hi __x = (__orivon_v4hi)__a, __y = (__orivon_v4hi)__b;
  __orivon_v8qi __r;
  for (int i = 0; i < 8; i++) __r[i] = __ORIVON_CLAMP(i < 4 ? __x[i] : __y[i - 4], -128, 127);
  return (__m64)__r;
}
__ORIVON_MMX __m64 _mm_packs_pu16(__m64 __a, __m64 __b) {
  __orivon_v4hi __x = (__orivon_v4hi)__a, __y = (__orivon_v4hi)__b;
  __orivon_v8qu __r;
  for (int i = 0; i < 8; i++) __r[i] = __ORIVON_CLAMP(i < 4 ? __x[i] : __y[i - 4], 0, 255);
  return (__m64)__r;
}
__ORIVON_MMX __m64 _mm_packs_pi32(__m64 __a, __m64 __b) {
  __orivon_v2si __x = (__orivon_v2si)__a, __y = (__orivon_v2si)__b;
  __orivon_v4hi __r;
  for (int i = 0; i < 4; i++) __r[i] = __ORIVON_CLAMP(i < 2 ? __x[i] : __y[i - 2], -32768, 32767);
  return (__m64)__r;
}

/* Shifts: a count past the lane's width gives 0, and the sign for an arithmetic right shift. */
#define __ORIVON_SHIFT(__name, __t, __n, __bits, __op)                                                                                 \
  __ORIVON_MMX __m64 __name##i_##__bits(__m64 __a, int __c) {                                                                          \
    __t __x = (__t)__a, __r;                                                                                                           \
    for (int i = 0; i < __n; i++) __r[i] = __op;                                                                                       \
    return (__m64)__r;                                                                                                                 \
  }                                                                                                                                    \
  __ORIVON_MMX __m64 __name##_##__bits(__m64 __a, __m64 __count) {                                                                     \
    unsigned long long __c = ((__orivon_v1du)__count)[0];                                                                              \
    return __name##i_##__bits(__a, __c > 64 ? 64 : (int)__c);                                                                          \
  }
#define __ORIVON_SLL(__w) ((unsigned)__c < __w ? __x[i] << __c : 0)
#define __ORIVON_SRL(__w) ((unsigned)__c < __w ? __x[i] >> __c : 0)
#define __ORIVON_SRA(__w) (__x[i] >> ((unsigned)__c < __w ? __c : __w - 1))
__ORIVON_SHIFT(_mm_sll, __orivon_v4hu, 4, pi16, __ORIVON_SLL(16))
__ORIVON_SHIFT(_mm_sll, __orivon_v2su, 2, pi32, __ORIVON_SLL(32))
__ORIVON_SHIFT(_mm_sll, __orivon_v1du, 1, si64, __ORIVON_SLL(64))
__ORIVON_SHIFT(_mm_srl, __orivon_v4hu, 4, pi16, __ORIVON_SRL(16))
__ORIVON_SHIFT(_mm_srl, __orivon_v2su, 2, pi32, __ORIVON_SRL(32))
__ORIVON_SHIFT(_mm_srl, __orivon_v1du, 1, si64, __ORIVON_SRL(64))
__ORIVON_SHIFT(_mm_sra, __orivon_v4hi, 4, pi16, __ORIVON_SRA(16))
__ORIVON_SHIFT(_mm_sra, __orivon_v2si, 2, pi32, __ORIVON_SRA(32))

/* The names with an underscore-m prefix. */
#define _m_empty _mm_empty
#define _m_from_int _mm_cvtsi32_si64
#define _m_to_int _mm_cvtsi64_si32
#define _m_from_int64 _mm_cvtsi64_m64
#define _m_to_int64 _mm_cvtm64_si64
#define _m_packsswb _mm_packs_pi16
#define _m_packssdw _mm_packs_pi32
#define _m_packuswb _mm_packs_pu16
#define _m_punpckhbw _mm_unpackhi_pi8
#define _m_punpckhwd _mm_unpackhi_pi16
#define _m_punpckhdq _mm_unpackhi_pi32
#define _m_punpcklbw _mm_unpacklo_pi8
#define _m_punpcklwd _mm_unpacklo_pi16
#define _m_punpckldq _mm_unpacklo_pi32
#define _m_paddb _mm_add_pi8
#define _m_paddw _mm_add_pi16
#define _m_paddd _mm_add_pi32
#define _m_paddsb _mm_adds_pi8
#define _m_paddsw _mm_adds_pi16
#define _m_paddusb _mm_adds_pu8
#define _m_paddusw _mm_adds_pu16
#define _m_psubb _mm_sub_pi8
#define _m_psubw _mm_sub_pi16
#define _m_psubd _mm_sub_pi32
#define _m_psubsb _mm_subs_pi8
#define _m_psubsw _mm_subs_pi16
#define _m_psubusb _mm_subs_pu8
#define _m_psubusw _mm_subs_pu16
#define _m_pmaddwd _mm_madd_pi16
#define _m_pmulhw _mm_mulhi_pi16
#define _m_pmullw _mm_mullo_pi16
#define _m_psllw _mm_sll_pi16
#define _m_psllwi _mm_slli_pi16
#define _m_pslld _mm_sll_pi32
#define _m_pslldi _mm_slli_pi32
#define _m_psllq _mm_sll_si64
#define _m_psllqi _mm_slli_si64
#define _m_psrlw _mm_srl_pi16
#define _m_psrlwi _mm_srli_pi16
#define _m_psrld _mm_srl_pi32
#define _m_psrldi _mm_srli_pi32
#define _m_psrlq _mm_srl_si64
#define _m_psrlqi _mm_srli_si64
#define _m_psraw _mm_sra_pi16
#define _m_psrawi _mm_srai_pi16
#define _m_psrad _mm_sra_pi32
#define _m_psradi _mm_srai_pi32
#define _m_pand _mm_and_si64
#define _m_pandn _mm_andnot_si64
#define _m_por _mm_or_si64
#define _m_pxor _mm_xor_si64
#define _m_pcmpeqb _mm_cmpeq_pi8
#define _m_pcmpeqw _mm_cmpeq_pi16
#define _m_pcmpeqd _mm_cmpeq_pi32
#define _m_pcmpgtb _mm_cmpgt_pi8
#define _m_pcmpgtw _mm_cmpgt_pi16
#define _m_pcmpgtd _mm_cmpgt_pi32

#endif
