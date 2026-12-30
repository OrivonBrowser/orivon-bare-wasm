// The free pages of a program's memory, which mmap, malloc and sbrk share (core/bottom/pages.c).
#ifndef ORIVON_PAGES_H
#define ORIVON_PAGES_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
  ORIVON_PAGES_TAKEN = 1, // something of the range is in use
  ORIVON_PAGES_NONE,      // the memory cannot grow so far
};

// `len` is whole pages everywhere. `*dirty` says whether they may hold something else than zeros.
// Where `len` pages in one piece are, the program's from now on, or 0.
uintptr_t __orivon_pages_take(size_t len, bool *dirty);
// The very pages at `at`: 0, or one of the two above.
int __orivon_pages_take_at(uintptr_t at, size_t len, bool *dirty);
void __orivon_pages_give(uintptr_t base, size_t len, bool dirty);
// Whether any of the range is nobody's.
bool __orivon_pages_free_in(uintptr_t start, uintptr_t end);
void __orivon_pages_atfork(int who);

#endif
