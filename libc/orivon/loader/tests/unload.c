// The life of a library that is opened and closed: constructors and destructors each time, first values again, what it registered with
// atexit, the libraries it needs, one that another's names are bound to, RTLD_NODELETE, threads and their keys, fork, a closing
// inside a destructor.
// build: forkpic
// lib: life counts binds keeps inner nodel key late
// covers: f:dlopen f:dlclose f:dlsym f:dl_iterate_phdr f:dladdr
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <fcntl.h>
#include <link.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
static void say(const char *s) { write(1, s, strlen(s)); }

#if defined(LIB_life)
static int zero[2000]; static int seven = 7; static __thread int mine = 3;
__attribute__((constructor(101))) static void early(void) { say(" up-early"); }
__attribute__((constructor)) static void up(void) { say(" up"); }
// A plain destructor would run before what atexit registered here when the library is closed, and after it when the program ends.
__attribute__((destructor(101))) static void latest(void) { say(" down-last"); }
static void one(void) { say(" atexit1"); }
void two(void) { say(" atexit2"); }
int life(void) {
  int sum = 0; for (int i = 0; i < 2000; i++) sum += zero[i]++;
  if (!sum) { atexit(one); atexit(two); }
  return sum + seven++ * 10000 + mine++ * 100000;
}
#elif defined(LIB_counts)
int count(void) { static int n; return ++n; }
__attribute__((destructor)) static void down(void) { say(" [counts gone]"); }
#elif defined(LIB_binds)
extern int count(void);
int counted(void) { return count(); }
__attribute__((destructor)) static void down(void) { say(" [binds gone]"); }
#elif defined(LIB_inner)
int inner(void) { static int n; return ++n; }
__attribute__((destructor)) static void down(void) { say(" [inner gone]"); }
#elif defined(LIB_keeps)
static void *held;
__attribute__((constructor)) static void up(void) { held = dlopen("./inner.so", RTLD_NOW); }
int keeps(void) { return ((int (*)(void))dlsym(held, "inner"))(); }
__attribute__((destructor)) static void down(void) { say(" [keeps closes"); dlclose(held); say("]"); }
#elif defined(LIB_nodel)
int nodel(void) { static int n; return ++n; }
#elif defined(LIB_key)
static pthread_key_t key;
__attribute__((constructor)) static void up(void) { if (pthread_key_create(&key, 0)) say(" no key!"); }
__attribute__((destructor)) static void down(void) { pthread_key_delete(key); }
int key_set(void) { pthread_setspecific(key, (void *)5); return (int)(long)pthread_getspecific(key); }
#elif defined(LIB_late)
static void done(void) { say(" late's atexit\n"); }
__attribute__((constructor)) static void up(void) { atexit(done); }
#else

static int call(void *h, const char *name) { int (*f)(void) = (int (*)(void))dlsym(h, name); return f ? f() : -1; }
static const char *wanted; static int seen;
static int each(struct dl_phdr_info *i, size_t size, void *data) { if (i->dlpi_name && strstr(i->dlpi_name, wanted)) seen++; return 0; }
static int there(const char *name) { wanted = name; seen = 0; dl_iterate_phdr(each, 0); return seen; }

static pthread_barrier_t gate;
static void *old;
static void *worker(void *arg) {
  printf("thread: %d\n", call(old, "life"));
  pthread_barrier_wait(&gate); pthread_barrier_wait(&gate);
  // The first one is gone and another is in its place, which this thread has yet to call.
  printf("thread, after: %d\n", call(old, "life"));
  return 0;
}
static void *opener(void *arg) {
  long bad = 0;
  for (int i = 0; i < 30; i++) {
    void *h = dlopen(arg, RTLD_NOW);
    if (!h || call(h, "count") < 1) bad++;
    if (h && dlclose(h)) bad++;
  }
  return (void *)bad;
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  for (int round = 0; round < 3; round++) {
    say("open:"); void *h = dlopen("./life.so", RTLD_NOW); void *same = dlopen("./life.so", RTLD_LAZY);
    printf("\nsame %d listed %d", h == same, there("life.so"));
    printf(" calls %d", call(h, "life")); printf(" %d", call(h, "life"));
    say("\nclose:"); int once = dlclose(h); printf(" once %d, still %d, then:", once, call(h, "life")); int last = dlclose(h);
    printf(" %d listed %d\n", last, there("life.so"));
  }
  void *h = dlopen("./life.so", RTLD_NOW); void *f = dlsym(h, "life"); Dl_info info;
  printf("\ndladdr: %d", dladdr(f, &info) && strstr(info.dli_fname, "life.so")); dlclose(h); printf(" and closed: %d\n", dladdr(f, &info) && info.dli_fname && strstr(info.dli_fname, "life.so"));

  void *counts = dlopen("./counts.so", RTLD_NOW | RTLD_GLOBAL), *binds = dlopen("./binds.so", RTLD_NOW);
  printf("bound: %d", call(binds, "counted")); printf(" close %d,", dlclose(counts));
  printf(" still %d;", call(binds, "counted")); printf(" close %d\n", dlclose(binds));
  counts = dlopen("./counts.so", RTLD_NOW); printf("anew: %d;", call(counts, "count")); printf(" %d\n", dlclose(counts));

  void *keeps = dlopen("./keeps.so", RTLD_NOW); printf("keeps: %d", call(keeps, "keeps")); printf(" %d;", call(keeps, "keeps"));
  printf(" %d", dlclose(keeps)); printf(" inner %d\n", there("inner.so"));

  void *n = dlopen("./nodel.so", RTLD_NOW | RTLD_NODELETE); printf("nodelete: %d", call(n, "nodel")); printf(" %d", dlclose(n));
  n = dlopen("./nodel.so", RTLD_NOW); printf(" %d", call(n, "nodel")); printf(" %d listed %d\n", dlclose(n), there("nodel.so"));

  int keys = 0; for (int i = 0; i < 300; i++) { void *k = dlopen("./key.so", RTLD_NOW); keys += k && call(k, "key_set") == 5; dlclose(k); }
  printf("keys: %d\n", keys);

  pthread_barrier_init(&gate, 0, 2);
  old = dlopen("./life.so", RTLD_NOW); printf("\nmain: %d\n", call(old, "life"));
  pthread_t t; pthread_create(&t, 0, worker, 0);
  pthread_barrier_wait(&gate); dlclose(old); say("\n"); counts = dlopen("./counts.so", RTLD_NOW); call(counts, "count"); old = dlopen("./life.so", RTLD_NOW); say("\n"); pthread_barrier_wait(&gate);
  pthread_join(t, 0);
  printf("main, after: %d, other %d;", call(old, "life"), call(counts, "count")); dlclose(old); dlclose(counts); say("\n");

  say("fork: "); void *parents = dlopen("./life.so", RTLD_NOW); call(parents, "life");
  pid_t pid = fork();
  if (!pid) {
    printf("\nchild has %d;", call(parents, "life")); int r = dlclose(parents); printf(" %d;", r);
    parents = dlopen("./life.so", RTLD_NOW); printf(" anew %d;", call(parents, "life")); _exit(dlclose(parents));
  }
  int status; waitpid(pid, &status, 0); printf("\nchild %d parent %d\n", status, call(parents, "life")); dlclose(parents); say("\n");

  int out = dup(1), quiet = open("/dev/null", 1); (void)quiet;
  dup2(quiet, 1);
  pthread_t ts[4]; long bad = 0; const char *names[] = { "./counts.so", "./counts.so", "./inner.so", "./counts.so" };
  for (int i = 0; i < 4; i++) pthread_create(&ts[i], 0, opener, (void *)names[i == 2 ? 0 : i]);
  for (int i = 0; i < 4; i++) { void *r; pthread_join(ts[i], &r); bad += (long)r; }
  dup2(out, 1);
  printf("four threads: bad %ld, left %d\n", bad, there("counts.so"));
  dlopen("./late.so", RTLD_NOW); puts("main returns");
  return 0;
}
#endif
