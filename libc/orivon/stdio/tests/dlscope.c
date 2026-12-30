// RTLD_LOCAL hides a library's names; the first global definition of a name wins; a closed library leaves the list and
// runs its destructors; a success clears an error that was never asked for.
// build: pic
// lib: base user other life
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <link.h>
#include <stdio.h>
#include <string.h>
#ifdef LIB_base
int base_value = 41;
int base_next(void) { return ++base_value; }
const char *who(void) { return "base"; }
#elif defined LIB_user
extern int base_next(void);
int user_uses(void) { return base_next(); }
#elif defined LIB_life
#include <unistd.h>
__attribute__((constructor)) static void up(void) { write(1, "ctor\n", 5); }
__attribute__((destructor)) static void down(void) { write(1, "dtor\n", 5); }
#elif defined LIB_other
// Weak, or this compiler puts it in line, as clang does on Linux and gcc does not.
__attribute__((weak)) const char *who(void) { return "other"; }
const char *ask_who(void) { return who(); }
#else
static int ours;
static int count(struct dl_phdr_info *i, size_t s, void *d) { if (i->dlpi_name && strstr(i->dlpi_name, "other.so")) ours++; return 0; }
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  void *base = dlopen("./base.so", RTLD_NOW | RTLD_LOCAL);
  printf("local hides %d\n", !dlsym(RTLD_DEFAULT, "base_next"));
  printf("user of local refused %d\n", !dlopen("./user.so", RTLD_NOW));
  dlopen("./base.so", RTLD_NOW | RTLD_GLOBAL);
  void *other = dlopen("./other.so", RTLD_NOW | RTLD_GLOBAL);
  printf("bound to %s\n", ((const char *(*)(void))dlsym(other, "ask_who"))());
  printf("close %d\n", dlclose(other));
  dl_iterate_phdr(count, NULL); printf("listed after close %d\n", ours > 0);
  dlopen("./no-such.so", RTLD_NOW); dlopen("./base.so", RTLD_NOW); printf("error after a success %d\n", dlerror() != NULL);
  void *l = dlopen("./life.so", RTLD_NOW); fflush(stdout); printf("close %d\n", dlclose(l)); fflush(stdout); dlopen("./life.so", RTLD_NOW); printf("reopened\n");
  return 0;
}
#endif
