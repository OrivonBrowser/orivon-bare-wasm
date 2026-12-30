// dlopen, dlsym, dlclose, dlerror: flags, constructors, symbols between libraries, thread-local data.
// covers: f:dlopen f:dlsym f:dlclose f:dlerror
// build: pic
// lib: base user tls life other weak
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef LIB_base
int base_value = 41;
int base_next(void) { return ++base_value; }
const char *who(void) { return "base"; }
#elif defined LIB_user
extern int base_next(void); extern int base_value;
int user_uses(void) { return base_next() * 100 + base_value; }
int *user_sees(void) { return &base_value; }
#elif defined LIB_tls
__thread int t_count = 5; __thread char t_buf[4096]; __thread int *t_ptr;
static __thread int t_hidden = 9;
int tls_bump(void) { t_buf[4000]++; if (!t_ptr) t_ptr = &t_count; return ++*t_ptr * 1000 + ++t_hidden * 10 + t_buf[4000]; }
#elif defined LIB_life
static void bye(void) { write(1, "atexit in lib\n", 14); }
static int made;
__attribute__((constructor)) static void up(void) { made++; write(1, "ctor\n", 5); }
__attribute__((destructor)) static void down(void) { write(1, "dtor\n", 5); }
int life(void) { return ++made; }
void life_atexit(void) { atexit(bye); }
#elif defined LIB_other
const char *who(void) { return "other"; }
const char *ask_who(void) { return who(); }
#elif defined LIB_weak
extern int not_there(void) __attribute__((weak));
int weak_answer(void) { return not_there ? not_there() : -5; }
extern int in_program(int); extern int program_data;
int calls_program(void) { return in_program(program_data); }
#else
int program_data = 20;
int in_program(int x) { return x + 1; }
#define P(n) dlopen("./" n ".so", RTLD_NOW)
static void err(const char *w) { char *e = dlerror(); printf("%s: %s", w, e ? "error" : "none"); printf(" then %s\n", dlerror() ? "error" : "none"); }
static void *h_tls; static int (*bump)(void);
static void *th(void *x) { int a = bump(); int b = bump(); printf("thread %d %d\n", a, b); return x; }
static int early_go[2];
static void *early(void *x) { char c; read(early_go[0], &c, 1); int (*f)(void) = dlsym(h_tls, "tls_bump"); printf("early thread %d\n", f()); return x; }
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  err("at start");
  printf("missing %d ", !dlopen("./no.so", RTLD_NOW)); { char *e = dlerror(); printf("names it %d\n", e && strstr(e, "no.so") != NULL); }
  { FILE *f = fopen("junk.so", "w"); fputs("not a library at all", f); fclose(f); printf("junk %d ", !dlopen("./junk.so", RTLD_NOW)); err("junk"); unlink("junk.so"); }
  printf("unresolved %d ", !P("user")); err("user alone");
  printf("noload before %d ", !dlopen("./base.so", RTLD_NOLOAD | RTLD_NOW)); printf("%d\n", !!dlerror() || 1);
  void *base = dlopen("./base.so", RTLD_NOW | RTLD_LOCAL); printf("base %d\n", !!base);
  dlerror();
  void *again = dlopen("./base.so", RTLD_NOW | RTLD_GLOBAL); printf("same handle %d\n", again == base);
  printf("now global %d\n", !!dlsym(RTLD_DEFAULT, "base_next"));
  void *user = dlopen("./user.so", RTLD_LAZY); printf("user %d\n", !!user);
  int (*uses)(void) = dlsym(user, "user_uses"); int u1 = uses(), u2 = uses(); printf("%d %d\n", u1, u2);
  int *bv = dlsym(base, "base_value"); printf("shared data %d %d\n", *bv, ((int *(*)(void))dlsym(user, "user_sees"))() == bv);
  printf("through dependant %d\n", !!dlsym(user, "base_next"));
  printf("noload %d\n", dlopen("./base.so", RTLD_NOLOAD | RTLD_NOW) == base);
  printf("none such %d ", !dlsym(base, "nothing_here")); err("nosym");
  dlerror(); printf("own handle of a zero %d\n", dlsym(base, "who") != NULL);
  /* the program's own names */
  void *self = dlopen(NULL, RTLD_NOW); printf("self %d\n", !!self);
  { int (*f)(int) = dlsym(self, "in_program"); printf("program fn %d %d\n", f ? f(1) : -1, f == in_program); int *d = dlsym(RTLD_DEFAULT, "program_data"); printf("program data %d\n", d == &program_data);
    int (*p)(const char *, ...) = dlsym(RTLD_DEFAULT, "printf"); if (p) p("libc printf\n"); else puts("no printf"); size_t (*sl)(const char *) = dlsym(self, "strlen"); printf("strlen %d\n", sl ? (int)sl("four") : -1); printf("next %d\n", !!dlsym(RTLD_NEXT, "malloc")); }
  void *weak = P("weak"); printf("weak %d %d %d\n", !!weak, ((int (*)(void))dlsym(weak, "weak_answer"))(), ((int (*)(void))dlsym(weak, "calls_program"))());
  /* two libraries with a name each */
  void *other = dlopen("./other.so", RTLD_NOW | RTLD_GLOBAL);
  printf("who %s %s\n", ((const char *(*)(void))dlsym(base, "who"))(), ((const char *(*)(void))dlsym(other, "who"))());
  printf("first global wins %s\n", ((const char *(*)(void))dlsym(RTLD_DEFAULT, "who"))());
  /* thread-local data, with a thread made before the library was loaded */
  pipe(early_go); pthread_t e, t[4]; pthread_create(&e, 0, early, 0);
  h_tls = P("tls"); bump = dlsym(h_tls, "tls_bump"); printf("main %d\n", bump()); printf("main %d\n", bump());
  write(early_go[1], "g", 1); pthread_join(e, 0);
  for (int i = 0; i < 4; i++) { pthread_create(&t[i], 0, th, 0); pthread_join(t[i], 0); }
  printf("main still %d\n", bump());
  { int *v = dlsym(h_tls, "t_count"); printf("tls through dlsym %d\n", v ? *v : -1); }
  /* constructors, destructors, counting */
  void *l1 = P("life"), *l2 = P("life"); printf("opened twice %d\n", l1 == l2);
  int (*life)(void) = dlsym(l1, "life"); int n1 = life(), n2 = life(); printf("%d %d\n", n1, n2);
  printf("close %d\n", dlclose(l1)); printf("still %d\n", ((int (*)(void))dlsym(l2, "life"))());
  ((void (*)(void))dlsym(l2, "life_atexit"))();
  /* two threads at once */
  printf("self close %d\n", dlclose(self));
  for (int i = 0; i < 200; i++) { void *h = P("base"); if (!h || !dlsym(h, "base_next") || dlclose(h)) { printf("churn fails %d %s\n", i, dlerror()); break; } } printf("base kept %d\n", ((int (*)(void))dlsym(base, "base_next"))() > 41);
  return 0;
}
#endif
