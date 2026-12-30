// Libraries that need others: the program linked with one that needs two that need a common one, the same names found through the
// tree, a constructor's order (what is needed first), one opened by dlopen whose needs go with it unless another holds them,
// interposing by the first library in the list, and an own function of the program over a library's.
// build: pic
// lib: common left:common right:common top:left,right deep plugin:deep,common early other:deep
// linked: early top common
// env: LD_LIBRARY_PATH=.
// covers: f:dlopen f:dlsym f:dlclose f:dl_iterate_phdr
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <link.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static void say(const char *s) { write(1, s, strlen(s)); }
#define LIFE(name) __attribute__((constructor)) static void up(void) { say("+" name " "); } __attribute__((destructor)) static void down(void) { say("-" name " "); }
#define CALLED __attribute__((weak))

#if defined(LIB_common)
LIFE("common") int shared_count; CALLED int which(void) { return 1; } int common_calls(void) { return which(); } const char *of_common = "common";
#elif defined(LIB_left)
extern int shared_count, which(void); LIFE("left") int left(void) { return ++shared_count * 10 + which(); }
#elif defined(LIB_right)
extern int shared_count, which(void); LIFE("right") int right(void) { return ++shared_count * 10 + which(); }
#elif defined(LIB_top)
extern int left(void), right(void); LIFE("top") int top(void) { return left() * 1000 + right(); } CALLED int in_program(void) { return 5; } int top_asks(void) { return in_program(); }
CALLED int twice_named(void) { return 2; } int top_twice(void) { return twice_named(); }
#elif defined(LIB_early)
LIFE("early") int early(void) { return 3; } CALLED int twice_named(void) { return 1; }
#elif defined(LIB_deep)
LIFE("deep") int deep(void) { static int n; return ++n; } int only_deep = 77;
#elif defined(LIB_plugin)
extern int deep(void), shared_count; LIFE("plugin") int plugin(void) { return deep() * 100 + shared_count; }
#elif defined(LIB_other)
extern int deep(void); LIFE("other") int other(void) { return deep(); }
#else
extern int top(void), early(void), shared_count, top_asks(void), top_twice(void), common_calls(void);
extern const char *of_common;
int in_program(void) { return 50; }
static int count; static int each(struct dl_phdr_info *i, size_t s, void *d) { if (strstr(i->dlpi_name, d)) count++; return 0; }
static int listed(const char *n) { count = 0; dl_iterate_phdr(each, (void *)n); return count; }
static int call(void *h, const char *n) { int (*f)(void) = (int (*)(void))dlsym(h, n); return f ? f() : -1; }
int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  printf("\ntop %d early %d", top(), early()); printf(" count %d %s\n", shared_count, of_common);
  printf("the program's wins %d, the first library's %d, own %d\n", top_asks(), top_twice(), common_calls());
  void *p = dlopen("./plugin.so", RTLD_NOW); printf("\nplugin %d", call(p, "plugin")); printf(" through its handle %d,", call(p, "deep"));
  int *d = dlsym(p, "only_deep"); printf(" data %d, not of all %d\n", d ? *d : -1, dlsym(RTLD_DEFAULT, "only_deep") != 0);
  void *deep = dlopen("./deep.so", RTLD_NOW | RTLD_NOLOAD); printf("deep is there %d", deep != 0); printf(" close %d\n", dlclose(p));
  printf("held by its own handle: %d plugin %d", listed("deep.so"), listed("plugin.so")); printf(" %d\n", call(deep, "deep"));
  dlclose(deep); printf("\nall gone: %d, common stays %d\n", listed("deep.so"), listed("common.so"));
  p = dlopen("./plugin.so", RTLD_NOW); void *o = dlopen("./other.so", RTLD_NOW); printf("\none deep: %d", call(p, "plugin")); printf(" %d ", call(o, "other"));
  dlclose(p); printf("still %d ", call(o, "other")); dlclose(o); printf("\nleft %d\n", listed("deep.so") + listed("other.so") + listed("plugin.so"));
  void *top_ = dlopen("./top.so", RTLD_NOW); printf("the linked one: %d, close %d", top_ != 0, dlclose(top_)); printf(" works %d\n", top());
  puts("end"); fflush(stdout);
  _exit(0);
}
#endif
