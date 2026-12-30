// Whether memory a call was handed is the program's to use. A call Linux makes answers EFAULT for an address that is
// not, where this memory would end the program with a trap, or take what is written at address 0.
#ifndef ORIVON_ADDRESS_H
#define ORIVON_ADDRESS_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Above this the addresses are the memory processes share, whose end only the host knows. Its last 64 KiB holds nothing:
// (void *)-1 and MAP_FAILED are there.
#define ORIVON_ARENA 0xc0000000u
#define ORIVON_LAST 0xffff0000u

static inline int __orivon_bad(const void *address, size_t length) {
  uintptr_t at = (uintptr_t)address;
  if (!length) return 0;
  if (!at) return 1;
  if (at >= ORIVON_ARENA) return at >= ORIVON_LAST || length > ORIVON_LAST - at;
  return (uint64_t)at + length > (uint64_t)__builtin_wasm_memory_size(0) * 65536u;
}

static inline int __orivon_bad_string(const char *text) {
  uintptr_t at = (uintptr_t)text;
  if (!at) return 1;
  if (at >= ORIVON_ARENA) return at >= ORIVON_LAST;
  uint64_t end = (uint64_t)__builtin_wasm_memory_size(0) * 65536u;
  return at >= end || !memchr(text, 0, (size_t)(end - at));
}

#endif
