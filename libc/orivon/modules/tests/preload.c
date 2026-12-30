// build: pic
// lib: extra
// env: LD_PRELOAD=./extra.so:./nowhere.so
// LD_PRELOAD and dlopen by the names of the parts of glibc: a preloaded library's constructor runs first, its functions
// answer the libraries', and RTLD_NEXT from it reaches the C library. $ORIGIN and the run path are the program's.
// covers: f:dlopen f:write
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#if defined(LIB_extra)

static void say(const char *text) { write(1, text, strlen(text)); }
__attribute__((constructor)) static void up(void) { say("preloaded\n"); }

int gethostname(char *name, size_t length) {
  int (*next)(char *, size_t) = (int (*)(char *, size_t))dlsym(RTLD_NEXT, "gethostname");
  if (!next) return -1;
  strncpy(name, "preload", length);
  return 0;
}

#else

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  int (*name_of)(char *, size_t) = (int (*)(char *, size_t))dlsym(RTLD_DEFAULT, "gethostname");
  char name[64];
  printf("first gethostname is the preloaded one: %d\n", name_of(name, sizeof name) == 0 && strcmp(name, "preload") == 0);
  const char *names[] = { "libc.so.6", "libm.so.6", "libdl.so.2", "libpthread.so.0", "librt.so.1" };
  for (int i = 0; i < 5; i++) printf("%s: %d\n", names[i], dlopen(names[i], RTLD_NOW) != 0);
  return 0;
}

#endif
