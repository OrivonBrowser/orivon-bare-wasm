// A program that opens and closes 60 plugins again and again, one after another and all at once, with a thread beside it that calls
// one that stays: every one works each time, and neither the memory nor the function table grows from one round to the next.
// build: pic
// lib: plug stays
// limit: 120
// covers: f:dlopen f:dlclose f:dlsym
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#if defined(LIB_plug)
static char room[100000]; static int calls = 1000; static __thread int mine;
__attribute__((weak)) int helper(int a) { return a * 2; }
static int by_pointer(int a) { return a + 1; }
int (*table[])(int) = { helper, by_pointer };
static char *made;
__attribute__((constructor)) static void up(void) { made = malloc(5000); memset(made, 1, 5000); }
__attribute__((destructor)) static void down(void) { free(made); }
int plug(int a) {
  int dirty = 0; for (int i = 0; i < (int)sizeof room; i += 997) { dirty += room[i]; room[i] = 1; }
  return dirty * 1000000 + calls++ + mine++ + table[0](a) + table[1](a) + made[4999];
}
#elif defined(LIB_stays)
int stays(int a) { return a + 7; }
#else

#define PLUGINS 60
static atomic_int stop, bad_calls; static atomic_long calls;
static int (*stays)(int);
static void *caller(void *arg) { while (!stop) { if (stays(3) != 10) bad_calls++; calls++; if (calls % 1000 == 0) usleep(100); } return 0; }
#ifdef __wasm__
static long pages(void) { return __builtin_wasm_memory_size(0); }
static long slot(int (*f)(int)) { return (long)f; }
#else
static long pages(void) { return 0; }
static long slot(int (*f)(int)) { return 0; }
#endif

int main(void) {
  char name[PLUGINS][20];
  static char bytes[1 << 20]; int from = open("./plug.so", O_RDONLY); ssize_t size = read(from, bytes, sizeof bytes); close(from);
  for (int i = 0; i < PLUGINS; i++) {
    sprintf(name[i], "./plug%02d.so", i);
    int to = open(name[i], O_CREAT | O_WRONLY | O_TRUNC, 0755); if (write(to, bytes, size) != size) return 1; close(to);
  }
  stays = (int (*)(int))dlsym(dlopen("./stays.so", RTLD_NOW), "stays");
  pthread_t t; pthread_create(&t, 0, caller, 0);
  long bad = 0, first_pages = 0, first_slot = 0, last_slot = 0;
  void *open_[PLUGINS];
  int rounds = getenv("ROUNDS") ? atoi(getenv("ROUNDS")) : 20;
  for (int round = 0; round < rounds; round++) {
    long most = 0;
    for (int i = 0; i < PLUGINS; i++) {
      void *h = dlopen(name[i], RTLD_NOW); int (*plug)(int) = h ? (int (*)(int))dlsym(h, "plug") : 0;
      if (!plug || plug(5) != 1000 + 10 + 6 + 1 || plug(5) != 101001002 + 10 + 6 + 1) bad++;
      if (h && dlclose(h)) bad++;
    }
    for (int i = 0; i < PLUGINS; i++) open_[i] = dlopen(name[i], i % 2 ? RTLD_NOW : RTLD_LAZY | RTLD_GLOBAL);
    for (int i = 0; i < PLUGINS; i++) {
      int (*plug)(int) = open_[i] ? (int (*)(int))dlsym(open_[i], "plug") : 0;
      if (!plug || plug(i) != 1000 + 2 * i + i + 1 + 1) bad++;
      if (slot(plug) > most) most = slot(plug);
    }
    // The order they go in is not the one they came in.
    for (int i = 0; i < PLUGINS; i++) if (dlclose(open_[i * 7 % PLUGINS])) bad++;
    if (round == 3) first_pages = pages(), first_slot = most;
    last_slot = most;
  }
  if (getenv("ROUNDS")) fprintf(stderr, "pages %ld %ld slots %ld %ld\n", first_pages, pages(), first_slot, last_slot);
  stop = 1; pthread_join(t, 0);
  printf("bad %ld, in the other thread %d, it ran %d\n", bad, bad_calls, calls > 0);
  printf("memory flat %d, table flat %d\n", pages() - first_pages <= 16, last_slot <= first_slot);
  return 0;
}
#endif
