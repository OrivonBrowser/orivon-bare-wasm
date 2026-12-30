// What the loader says of what is loaded.
// covers: f:dlinfo f:dl_iterate_phdr f:dladdr
// build: pic
// lib: one
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <errno.h>
#include <link.h>
#include <stdio.h>
#include <string.h>
#ifdef LIB_one
int one_data = 1;
int one_fn(void) { return 1; }
static int hidden(void) { return 2; }
void *one_hidden(void) { return hidden; }
#else
static int seen, ours, stop_seen;
static int count(struct dl_phdr_info *i, size_t s, void *d) { seen++; if (i->dlpi_name && strstr(i->dlpi_name, "one.so")) ours++; if (s < sizeof(void *) * 3) puts("small"); return 0; }
static int stop(struct dl_phdr_info *i, size_t s, void *d) { stop_seen++; return 42; }
static void local_fn(void) {}
int main(void) {
  int r = dl_iterate_phdr(count, NULL); printf("iterate %d some %d ours %d\n", r, seen >= 1, ours);
  void *h = dlopen("./one.so", RTLD_NOW); int (*f)(void) = dlsym(h, "one_fn");
  seen = ours = 0; r = dl_iterate_phdr(count, NULL); printf("after open ours %d\n", ours);
  r = dl_iterate_phdr(stop, NULL); printf("stops %d %d\n", r, stop_seen);
  Dl_info i; memset(&i, 0, sizeof i); r = dladdr((void *)f, &i);
  printf("dladdr lib %d file %d name %s addr %d base %d\n", !!r, r && i.dli_fname && strstr(i.dli_fname, "one.so") != NULL, r && i.dli_sname ? i.dli_sname : "-", r && i.dli_saddr == (void *)f, r && i.dli_fbase != NULL);
  r = dladdr(dlsym(h, "one_data"), &i); printf("dladdr data %d name %s\n", !!r, r && i.dli_sname ? i.dli_sname : "-");
  r = dladdr(NULL, &i); printf("dladdr null %d\n", r);
  { int x; r = dladdr(&x, &i); printf("dladdr stack %d\n", r); }
  r = dladdr((void *)local_fn, &i); printf("dladdr program %d name %s\n", !!r, r && i.dli_sname ? i.dli_sname : "-");
  struct link_map *m = NULL; errno = 0; r = dlinfo(h, RTLD_DI_LINKMAP, &m); printf("linkmap %d %d %d\n", r, m != NULL, m && m->l_name && strstr(m->l_name, "one.so") != NULL);
  r = dlinfo(h, 9999, &m); printf("bad request %d %d\n", r, dlerror() != NULL);
  printf("close %d\n", dlclose(h));
  return 0;
}
#endif
