/* C23's counts of bits. */
#ifndef _STDBIT_H
#define _STDBIT_H 1
#include <features.h>
#define __STDC_VERSION_STDBIT_H__ 202311L
#define __STDC_ENDIAN_LITTLE__ __ORDER_LITTLE_ENDIAN__
#define __STDC_ENDIAN_BIG__ __ORDER_BIG_ENDIAN__
#define __STDC_ENDIAN_NATIVE__ __BYTE_ORDER__
#ifndef __cplusplus
#include <stdbool.h>
#endif
#ifdef __cplusplus
extern "C" {
#endif
#define __ORIVON_BITS(name, type) \
static __inline__ unsigned stdc_leading_zeros_##name(type x) { return x ? (unsigned)(__builtin_clzll(x) - (64 - (int)sizeof(x) * 8)) : (unsigned)sizeof(x) * 8; } \
static __inline__ unsigned stdc_leading_ones_##name(type x) { return stdc_leading_zeros_##name((type)~x); } \
static __inline__ unsigned stdc_trailing_zeros_##name(type x) { return x ? (unsigned)__builtin_ctzll(x) : (unsigned)sizeof(x) * 8; } \
static __inline__ unsigned stdc_trailing_ones_##name(type x) { return stdc_trailing_zeros_##name((type)~x); } \
static __inline__ unsigned stdc_first_leading_zero_##name(type x) { return (type)~x ? stdc_leading_ones_##name(x) + 1 : 0; } \
static __inline__ unsigned stdc_first_leading_one_##name(type x) { return x ? stdc_leading_zeros_##name(x) + 1 : 0; } \
static __inline__ unsigned stdc_first_trailing_zero_##name(type x) { return (type)~x ? stdc_trailing_ones_##name(x) + 1 : 0; } \
static __inline__ unsigned stdc_first_trailing_one_##name(type x) { return x ? stdc_trailing_zeros_##name(x) + 1 : 0; } \
static __inline__ unsigned stdc_count_ones_##name(type x) { return (unsigned)__builtin_popcountll(x); } \
static __inline__ unsigned stdc_count_zeros_##name(type x) { return stdc_count_ones_##name((type)~x); } \
static __inline__ bool stdc_has_single_bit_##name(type x) { return stdc_count_ones_##name(x) == 1; } \
static __inline__ unsigned stdc_bit_width_##name(type x) { return (unsigned)sizeof(x) * 8 - stdc_leading_zeros_##name(x); } \
static __inline__ type stdc_bit_floor_##name(type x) { return x ? (type)((type)1 << (stdc_bit_width_##name(x) - 1)) : (type)0; } \
static __inline__ type stdc_bit_ceil_##name(type x) { return x <= 1 ? (type)1 : (type)((type)2 << (stdc_bit_width_##name((type)(x - 1)) - 1)); }
__ORIVON_BITS(uc, unsigned char)
__ORIVON_BITS(us, unsigned short)
__ORIVON_BITS(ui, unsigned)
__ORIVON_BITS(ul, unsigned long)
__ORIVON_BITS(ull, unsigned long long)
#undef __ORIVON_BITS
#ifdef __cplusplus
}
#else
#define __ORIVON_BIT(name, x) _Generic((x), unsigned char: name##_uc, unsigned short: name##_us, unsigned: name##_ui, \
	unsigned long: name##_ul, unsigned long long: name##_ull)(x)
#define stdc_leading_zeros(x) __ORIVON_BIT(stdc_leading_zeros, x)
#define stdc_leading_ones(x) __ORIVON_BIT(stdc_leading_ones, x)
#define stdc_trailing_zeros(x) __ORIVON_BIT(stdc_trailing_zeros, x)
#define stdc_trailing_ones(x) __ORIVON_BIT(stdc_trailing_ones, x)
#define stdc_first_leading_zero(x) __ORIVON_BIT(stdc_first_leading_zero, x)
#define stdc_first_leading_one(x) __ORIVON_BIT(stdc_first_leading_one, x)
#define stdc_first_trailing_zero(x) __ORIVON_BIT(stdc_first_trailing_zero, x)
#define stdc_first_trailing_one(x) __ORIVON_BIT(stdc_first_trailing_one, x)
#define stdc_count_ones(x) __ORIVON_BIT(stdc_count_ones, x)
#define stdc_count_zeros(x) __ORIVON_BIT(stdc_count_zeros, x)
#define stdc_has_single_bit(x) __ORIVON_BIT(stdc_has_single_bit, x)
#define stdc_bit_width(x) __ORIVON_BIT(stdc_bit_width, x)
#define stdc_bit_floor(x) __ORIVON_BIT(stdc_bit_floor, x)
#define stdc_bit_ceil(x) __ORIVON_BIT(stdc_bit_ceil, x)
#endif
#endif
