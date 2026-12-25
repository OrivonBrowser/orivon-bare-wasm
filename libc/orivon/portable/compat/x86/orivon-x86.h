/* What x86 code asks for beside vectors: the time stamp counter, pause, CRC-32C, bit counts. */
#ifndef ORIVON_COMPAT_X86_H
#define ORIVON_COMPAT_X86_H
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#define ORIVON_X86 static __inline__ __attribute__((__always_inline__, __unused__))

/* The counter of a processor counts cycles; here it counts nanoseconds of the monotonic clock, which keeps order and differences. */
ORIVON_X86 unsigned long long __rdtsc(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return (unsigned long long)now.tv_sec * 1000000000u + (unsigned long long)now.tv_nsec;
}
ORIVON_X86 unsigned long long __rdtscp(unsigned int *processor) { *processor = 0; return __rdtsc(); }
#define _rdtsc() __rdtsc()

#include <features.h> /* __builtin_ia32_pause */
#define __builtin_ia32_rdtsc() __rdtsc()

ORIVON_X86 unsigned int __orivon_crc32c(unsigned int crc, unsigned long long value, int bytes) {
  static const uint32_t table[16] = { 0x00000000, 0x105ec76f, 0x20bd8ede, 0x30e349b1, 0x417b1dbc, 0x5125dad3, 0x61c69362, 0x7198540d,
                                      0x82f63b78, 0x92a8fc17, 0xa24bb5a6, 0xb21572c9, 0xc38d26c4, 0xd3d3e1ab, 0xe330a81a, 0xf36e6f75 };
  for (int byte = 0; byte < bytes; byte++) {
    crc ^= (unsigned int)(value >> (8 * byte)) & 0xff;
    crc = (crc >> 4) ^ table[crc & 15];
    crc = (crc >> 4) ^ table[crc & 15];
  }
  return crc;
}
ORIVON_X86 unsigned int _mm_crc32_u8(unsigned int crc, unsigned char value) { return __orivon_crc32c(crc, value, 1); }
ORIVON_X86 unsigned int _mm_crc32_u16(unsigned int crc, unsigned short value) { return __orivon_crc32c(crc, value, 2); }
ORIVON_X86 unsigned int _mm_crc32_u32(unsigned int crc, unsigned int value) { return __orivon_crc32c(crc, value, 4); }
ORIVON_X86 unsigned long long _mm_crc32_u64(unsigned long long crc, unsigned long long value) { return __orivon_crc32c((unsigned int)crc, value, 8); }

ORIVON_X86 int _mm_popcnt_u32(unsigned int value) { return __builtin_popcount(value); }
ORIVON_X86 long long _mm_popcnt_u64(unsigned long long value) { return __builtin_popcountll(value); }
#define _popcnt32(value) _mm_popcnt_u32(value)
#define _popcnt64(value) _mm_popcnt_u64(value)
ORIVON_X86 unsigned int _tzcnt_u32(unsigned int value) { return value ? (unsigned int)__builtin_ctz(value) : 32; }
ORIVON_X86 unsigned long long _tzcnt_u64(unsigned long long value) { return value ? (unsigned long long)__builtin_ctzll(value) : 64; }
ORIVON_X86 unsigned int _lzcnt_u32(unsigned int value) { return value ? (unsigned int)__builtin_clz(value) : 32; }
ORIVON_X86 unsigned long long _lzcnt_u64(unsigned long long value) { return value ? (unsigned long long)__builtin_clzll(value) : 64; }
ORIVON_X86 int _bit_scan_forward(int value) { return __builtin_ctz(value); }
ORIVON_X86 int _bit_scan_reverse(int value) { return 31 - __builtin_clz(value); }
#define _bswap(value) ((int)__builtin_bswap32(value))
#define _bswap64(value) ((long long)__builtin_bswap64(value))
#endif
