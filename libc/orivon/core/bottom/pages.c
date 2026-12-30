// The pages of a program's memory that nobody has: what munmap, free and a failed growth leave. mmap, malloc and sbrk all take
// from here before the memory grows and give back here, so that what one of them had is there for the others in one piece. The
// memory itself never shrinks.
//
// One bit a page, for all the pages a memory can have: giving back never needs room, whatever is free and in however many pieces.
//
// The lock is the last one taken: nothing here waits or calls an allocator with it held, so whoever holds another may ask.
#include <stdbool.h>
#include <stdint.h>
#include <orivon_pages.h>
#include <__macro_PAGESIZE.h>

#define PAGE ((size_t)PAGESIZE)
#define MOST_PAGES 65535 // the last page stays unused: what ends there ends at address 0
#define WORDS (65536 / 64)

static uint64_t spare[WORDS]; // free pages; no bit past the end of the memory is ever set
static uint64_t dirt[WORDS];  // free pages that may hold something else than zeros
static volatile int lock[1];

void __lock(volatile int *);
void __unlock(volatile int *);
int __orivon_may_grow(size_t bytes);

void __orivon_pages_atfork(int who) {
  if (who < 0) __lock(lock);
  else if (!who) __unlock(lock);
  else lock[0] = 0;
}

static size_t top(void) { return __builtin_wasm_memory_size(0); }

// The first page of [at, end) that is free, or that is not: `end` where there is none.
static size_t find(size_t at, size_t end, bool free) {
  while (at < end) {
    uint64_t word = (free ? spare[at / 64] : ~spare[at / 64]) >> at % 64;
    if (word) {
      at += (size_t)__builtin_ctzll(word);
      return at < end ? at : end;
    }
    at = (at / 64 + 1) * 64;
  }
  return end;
}

static void set(uint64_t *bits, size_t at, size_t end, bool on) {
  while (at < end) {
    size_t stop = (at / 64 + 1) * 64;
    if (stop > end) stop = end;
    uint64_t mask = (stop - at == 64 ? ~0ull : (1ull << (stop - at)) - 1) << at % 64;
    if (on) bits[at / 64] |= mask;
    else bits[at / 64] &= ~mask;
    at = stop;
  }
}

static void give(size_t at, size_t end, bool dirty) {
  set(spare, at, end, true);
  set(dirt, at, end, dirty);
}

// Whether no run of `pages` can start in a word: none inside it is long enough, and none goes on into the next.
static bool too_short(uint64_t word, size_t pages) {
  if (word >> 63) return false;
  if (pages >= 2) word &= word >> 1;
  if (pages >= 4) word &= word >> 2;
  return !word;
}

// Takes [at, end), which is free, and answers whether it may hold something else than zeros.
static bool cut(size_t at, size_t end) {
  bool dirty = false;
  for (size_t i = at; i < end && !dirty;) {
    size_t stop = (i / 64 + 1) * 64;
    if (stop > end) stop = end;
    dirty = (dirt[i / 64] >> i % 64) << (64 - (stop - i)) != 0;
    i = stop;
  }
  set(spare, at, end, false);
  return dirty;
}

// More memory: 0 where there is none. Another thread may grow it at the same time, so where the new pages are is told, not known.
static size_t grow(size_t pages) {
  size_t had = top();
  if (pages > MOST_PAGES || had > MOST_PAGES - pages || !__orivon_may_grow(pages * PAGE)) return 0;
  size_t old = __builtin_wasm_memory_grow(0, pages);
  if (old == SIZE_MAX) return 0;
  if (old > MOST_PAGES - pages) {
    give(old, MOST_PAGES, false);
    return 0;
  }
  return old;
}

static int take_at(size_t at, size_t end, bool *dirty) {
  size_t size = top();
  if (at >= end || end > MOST_PAGES) return ORIVON_PAGES_NONE;
  // What is missing may lie past the end of the memory, where all below it is free.
  if (at > size || find(at, end < size ? end : size, false) < (end < size ? end : size)) return ORIVON_PAGES_TAKEN;
  if (end > size) {
    size_t grown = grow(end - size);
    if (!grown) return ORIVON_PAGES_NONE;
    give(grown, grown + end - size, false);
    if (grown != size) return ORIVON_PAGES_TAKEN;
  }
  *dirty = cut(at, end);
  return 0;
}

int __orivon_pages_take_at(uintptr_t at, size_t len, bool *dirty) {
  __lock(lock);
  int failed = len > UINTPTR_MAX - at ? ORIVON_PAGES_NONE : take_at(at / PAGE, (at + len) / PAGE, dirty);
  __unlock(lock);
  return failed;
}

uintptr_t __orivon_pages_take(size_t len, bool *dirty) {
  size_t pages = len / PAGE, found = 0, least = SIZE_MAX, last = 0;
  if (!pages) return 0;
  __lock(lock);
  // The smallest run that is long enough, so that the long ones stay whole for what needs them.
  size_t size = top();
  for (size_t at = 0; least != pages && (at = find(at, size, true)) < size;) {
    size_t next = (at / 64 + 1) * 64;
    if (next <= size && too_short(spare[at / 64], pages)) {
      at = next;
      continue;
    }
    size_t end = find(at, size, false);
    if (end - at >= pages && end - at < least) {
      found = at;
      least = end - at;
    }
    if (end == size) last = at;
    at = end;
  }
  if (found) {
    *dirty = cut(found, found + pages);
  } else if (last && !take_at(last, last + pages, dirty)) {
    // A run at the end of the memory needs only what it lacks.
    found = last;
  } else {
    found = grow(pages);
    *dirty = false;
  }
  __unlock(lock);
  return found * PAGE;
}

void __orivon_pages_give(uintptr_t base, size_t len, bool dirty) {
  if (!len) return;
  __lock(lock);
  give(base / PAGE, base / PAGE + len / PAGE, dirty);
  __unlock(lock);
}

bool __orivon_pages_free_in(uintptr_t start, uintptr_t end) {
  size_t size = top(), last = end / PAGE < size ? end / PAGE : size;
  __lock(lock);
  bool found = find(start / PAGE, last, true) < last;
  __unlock(lock);
  return found;
}
