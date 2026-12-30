// build: pic
// flags: -Wno-implicit-function-declaration
// env: LD_LIBRARY_PATH=.
// lib: defined plugin
// linked: defined
// A program and its shared libraries that declare each other's functions otherwise: one it is linked with, and one it opens.
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#ifdef LIB_defined
#include "../defined/pairs.c"
#elif defined LIB_plugin
// These are the program's, and the first library's, which it is not linked with.
extern void own_int (int);
extern long long own_void ();
extern int own_wide (int), own_double (double);
extern void f_two (int, int, int);
extern int f_long (long long);
extern int own_say ();
__thread int calls;
void plugin (int from) {
  calls++;
  own_int(from); own_void(from, 2, 3); printf("wide %d\n", own_wide(from)); printf("own double %d\n", own_double(0.1f));
  f_two(from, 2, 3); printf("long %d\n", f_long(from)); printf("calls %d\n", calls); fflush(stdout);
}
int plugin_text (const char *text, int more) { printf("plugin %s %d\n", text, more); fflush(stdout); return 9; }
#else
int own_int (int a) { printf("int %d\n", a); fflush(stdout); return a; }
void own_void (int a) { printf("void %d\n", a); fflush(stdout); }
int own_wide (long long a) { return (int)a + 1; }
int own_double (float f) { unsigned u; memcpy(&u, &f, 4); return u == 0xa0000000; }
extern void f_one ();
extern int f_five (), f_wide_last (), f_say (), f_sum (), f_nothing (int);
extern float f_float ();
extern double f_mean ();
extern void *f_where (void);
extern int f_two ();
static void *thread (void *handle) {
  void (*plugin) (int, int) = (void (*)(int, int))dlsym(handle, "plugin"); f_say("thread %s\n", "one"); plugin(2, 0); return 0;
}
int main (void) {
  pthread_t id;
  f_one(1, 2, 3); f_nothing(4); printf("%d\n", f_five(1, 2, 3, 4, 5, 6)); printf("%d\n", f_wide_last(3, 4LL));
  printf("%g\n", f_float(1.1)); f_say("%d %s %g\n", 1, "two", 3.5); printf("%d %g\n", f_sum(3, 1, 2, 3), f_mean(2, 1.0, 2.0));
  printf("same place %d\n", f_where() == (void *)f_two); fflush(stdout);
  void *handle = dlopen("plugin.so", RTLD_NOW); if (!handle) { printf("no plugin: %s\n", dlerror()); return 1; }
  ((void (*)(int))dlsym(handle, "plugin"))(1);
  pthread_create(&id, 0, thread, handle); pthread_join(id, 0);
  ((void (*)(const char *))dlsym(handle, "plugin_text")) == 0 ? 0 : ((int (*)(const char *, int, int))dlsym(handle, "plugin_text"))("text", 8, 9);
  return 0;
}
#endif
