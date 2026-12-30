// Where the loader looks for a name: RTLD_LOCAL and RTLD_GLOBAL, a library opened again with RTLD_GLOBAL, the first definition for
// functions and data alike, RTLD_DEEPBIND, RTLD_NEXT, what a handle answers for the libraries it needs, names that are missing at
// once and when called, RTLD_NOLOAD, the reference counts, dlerror.
// build: pic
// flags: -Wl,-E
// lib: base user first second third chain missing weak opens
// covers: f:dlopen f:dlsym f:dlclose f:dlerror
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#define OWN __attribute__((weak))   // not put in line: a call goes by name, as gcc's -fPIC has it

#if defined(LIB_base)
int base_value = 41;
int base_next(void) { return ++base_value; }
#elif defined(LIB_user)
extern int base_next(void);
extern int base_value;
int user_uses(void) { return base_next() * 1000 + base_value; }
#elif defined(LIB_first) || defined(LIB_second) || defined(LIB_third)
#ifdef LIB_first
#define N 1
#elif defined LIB_second
#define N 2
#else
#define N 3
#endif
#define P(a, b) P2(a, b)
#define P2(a, b) a##b
OWN int number(void) { return N; }
OWN int in_program(void) { return N; }
OWN int data_of = N;
OWN double other_type(void) { return N; }
// Not weak: the compiler calls it directly, unlike the others.
static volatile int nth = N;
__attribute__((noinline)) int strong(void) { return nth; }
int P(ask_strong_, N)(void) { return strong(); }
int P(ask_number_, N)(void) { return number(); }
int P(ask_program_, N)(void) { return in_program(); }
int P(ask_data_, N)(void) { return data_of; }
int P(ask_pointer_, N)(void) { int (*volatile p)(void) = number; return p(); }
void *P(address_, N)(void) { return (void *)number; }
int P(ask_type_, N)(void) { return (int)other_type(); }
#elif defined(LIB_chain)
OWN int number(void) { return 9; }
int chained(void) {
  int (*next)(void) = (int (*)(void))dlsym(RTLD_NEXT, "number");
  return next ? 100 + next() : -1;
}
size_t strlen(const char *s) {
  size_t (*next)(const char *) = (size_t (*)(const char *))dlsym(RTLD_NEXT, "strlen");
  return next(s) + 1000;
}
#elif defined(LIB_missing)
extern int nowhere_at_all(void);
int fine(void) { return 5; }
int breaks(void) { return nowhere_at_all(); }
#elif defined(LIB_weak)
extern int nowhere_weak(void) __attribute__((weak));
extern int nowhere_data __attribute__((weak));
int weak_seen(void) { return (nowhere_weak ? 1 : 0) + (&nowhere_data ? 2 : 0); }
#elif defined(LIB_opens)
static void *held;
__attribute__((constructor)) static void up(void) { held = dlopen("./base.so", RTLD_NOW); printf("a constructor opens: %d\n", held != 0); }
__attribute__((destructor)) static void down(void) { printf("a destructor closes: %d\n", dlclose(held)); }
#else

int in_program(void) { return 50; }

static int call(void *h, const char *name) {
  int (*f)(void) = (int (*)(void))dlsym(h, name);
  return f ? f() : -1;
}
static int has(void *h, const char *name) { int found = dlsym(h, name) != 0; dlerror(); return found; }

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  void *self = dlopen(0, RTLD_NOW), *empty = dlopen("", RTLD_NOW);
  printf("the program: %d, by an empty name %d\n", self != 0, empty == self);
  printf("no mode: %d,", dlopen("./base.so", 0) != 0); printf(" says why %d\n", dlerror() != 0);
  printf("not loaded: %d\n", dlopen("./base.so", RTLD_NOW | RTLD_NOLOAD) != 0); dlerror();

  void *base = dlopen("./base.so", RTLD_NOW | RTLD_LOCAL);
  printf("local: default %d, program %d, handle %d\n", has(RTLD_DEFAULT, "base_next"), has(self, "base_next"), has(base, "base_next"));
  printf("a user of a local one, at once: %d\n", dlopen("./user.so", RTLD_NOW) != 0);
  const char *why = dlerror();
  printf("names what is missing: %d\n", why && (strstr(why, "base_next") || strstr(why, "base_value")));
  printf("data is never late: %d\n", dlopen("./user.so", RTLD_LAZY) != 0); dlerror();
  printf("the same handle: %d\n", dlopen("./base.so", RTLD_NOW | RTLD_NOLOAD | RTLD_GLOBAL) == base);
  printf("global now: default %d, program %d\n", has(RTLD_DEFAULT, "base_next"), has(self, "base_next"));
  void *user = dlopen("./user.so", RTLD_NOW);
  printf("user: %d", call(user, "user_uses")); printf(" base: %d\n", *(int *)dlsym(base, "base_value"));

  void *first = dlopen("./first.so", RTLD_NOW | RTLD_GLOBAL), *second = dlopen("./second.so", RTLD_NOW | RTLD_GLOBAL);
  void *third = dlopen("./third.so", RTLD_NOW | RTLD_LOCAL | RTLD_DEEPBIND);
  printf("first: %d %d %d\n", call(first, "ask_number_1"), call(first, "ask_program_1"), call(first, "ask_data_1"));
  printf("second: %d %d %d by pointer %d\n", call(second, "ask_number_2"), call(second, "ask_program_2"), call(second, "ask_data_2"), call(second, "ask_pointer_2"));
  printf("deep: %d %d %d by pointer %d\n", call(third, "ask_number_3"), call(third, "ask_program_3"), call(third, "ask_data_3"), call(third, "ask_pointer_3"));
  printf("not weak: %d %d %d, own %d %d\n", call(first, "ask_strong_1"), call(second, "ask_strong_2"), call(third, "ask_strong_3"), call(second, "strong"), call(third, "strong"));
  printf("own by handle: %d %d %d\n", call(first, "number"), call(second, "number"), call(third, "number"));
  printf("own data by handle: %d %d\n", *(int *)dlsym(second, "data_of"), *(int *)dlsym(third, "data_of"));
  printf("default: %d\n", call(RTLD_DEFAULT, "number"));
  void *(*a1)(void) = (void *(*)(void))dlsym(first, "address_1"), *(*a2)(void) = (void *(*)(void))dlsym(second, "address_2");
  printf("one address: %d %d\n", a1() == a2(), a1() == dlsym(RTLD_DEFAULT, "number"));

  void *chain = dlopen("./chain.so", RTLD_NOW);
  printf("next: %d, strlen %d\n", call(chain, "chained"), (int)((size_t (*)(const char *))dlsym(chain, "strlen"))("four"));
  printf("the program's strlen: %d\n", (int)strlen("four"));

  printf("missing function at once: %d\n", dlopen("./missing.so", RTLD_NOW) != 0);
  why = dlerror(); printf("named: %d\n", why && strstr(why, "nowhere_at_all") != 0);
  void *lazy = dlopen("./missing.so", RTLD_LAZY);
  printf("missing function later: %d, others work %d\n", lazy != 0, lazy ? call(lazy, "fine") : -1);
  void *weak = dlopen("./weak.so", RTLD_NOW);
  printf("weak: %d\n", weak ? call(weak, "weak_seen") : -1);

  dlopen("./no-such.so", RTLD_NOW); void *again = dlopen("./base.so", RTLD_NOW);
  printf("error after a success: %d\n", dlerror() != 0); dlclose(again);
  dlsym(self, "no_such_name"); dlsym(self, "in_program"); printf("after a found name: %d\n", dlerror() != 0);
  printf("missing name: %d", dlsym(self, "no_such_name") != 0); printf(" told %d", dlerror() != 0); printf(" once %d\n", dlerror() != 0);

  // base: opened by its handle twice (local, promoted), and by user's symbols
  int closes = 0; while (closes < 10 && dlclose(base) == 0) { closes++; if (!dlopen("./base.so", RTLD_NOW | RTLD_NOLOAD)) break; dlclose(base); }
  dlerror();
  void *opens = dlopen("./opens.so", RTLD_NOW); printf("opens: %d\n", dlclose(opens));
  puts("end");
  return 0;
}
#endif
