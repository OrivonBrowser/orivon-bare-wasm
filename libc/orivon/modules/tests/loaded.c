// build: pic
// lib: one two
// What a program asks about the modules it runs: dladdr, dl_iterate_phdr, dlinfo, the handles of dlopen, RTLD_NEXT,
// the order of constructors and destructors, and what dlerror says.
// covers: f:dladdr f:dlclose f:dlerror f:dlopen f:dlsym f:write
#include <dlfcn.h>
#include <gnu/lib-names.h>
#include <link.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#if defined(LIB_one)

__thread int per_thread = 40;
int one_data[8] = { 1, 2, 3 };
int one_function(int x) { return x + 1; }
int ask_next(const char *text) {
  size_t (*next)(const char *) = (size_t (*)(const char *))dlsym(RTLD_NEXT, "strlen");
  int length = next ? (int)next(text) : -1;
  return length;
}
int bump(void) { return ++per_thread; }
static void say(const char *text) { write(1, text, strlen(text)); }
__attribute__((constructor)) static void up(void) { say("one: up\n"); }
__attribute__((destructor)) static void down(void) { say("one: down\n"); }

#elif defined(LIB_two)

static void say(const char *text) { write(1, text, strlen(text)); }
__attribute__((constructor)) static void up(void) { say("two: up\n"); }

#else

int in_main_data = 7;
int in_main(void) { return 3; }

static const char *base(const char *path) {
  const char *slash = path ? strrchr(path, '/') : 0;
  return slash ? slash + 1 : path;
}

static void about(const char *what, const void *address) {
  Dl_info info;
  if (!dladdr(address, &info)) { printf("%s: none\n", what); return; }
  const char *file = base(info.dli_fname);
  printf("%s: file %s, base %d, name %s, at %d\n", what, strstr(file, ".so") ? file : "program", info.dli_fbase != 0,
         info.dli_sname ? info.dli_sname : "(none)", info.dli_saddr == address);
}

struct seen { const void *address; int found; int with_libraries; int objects; unsigned long long adds; };

static int visit(struct dl_phdr_info *info, size_t size, void *data) {
  struct seen *seen = data;
  seen->objects++;
  seen->adds = info->dlpi_adds;
  if (strstr(info->dlpi_name, "one.so") || strstr(info->dlpi_name, "two.so")) seen->with_libraries++;
  for (int i = 0; i < info->dlpi_phnum; i++) {
    const ElfW(Phdr) *header = &info->dlpi_phdr[i];
    uintptr_t start = info->dlpi_addr + header->p_vaddr;
    if (header->p_type == PT_LOAD && (uintptr_t)seen->address >= start && (uintptr_t)seen->address < start + header->p_memsz)
      seen->found = 1;
  }
  return 0;
}

static struct seen holds(const void *address) {
  struct seen seen = { .address = address };
  dl_iterate_phdr(visit, &seen);
  return seen;
}

static void *thread(void *bump) { return (void *)(long)((int (*)(void))bump)(); }

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  struct seen before = holds((void *)in_main);
  printf("iterate: main code %d, main data %d, libraries %d\n", before.found, holds(&in_main_data).found, before.with_libraries);

  void *one = dlopen("./one.so", RTLD_NOW | RTLD_GLOBAL);
  printf("opened one: %d\n", one != 0);
  if (!one) { puts(dlerror()); return 1; }
  void *two = dlopen("./two.so", RTLD_NOW | RTLD_GLOBAL);
  int (*function)(int) = (int (*)(int))dlsym(one, "one_function");
  int *data = dlsym(one, "one_data");
  printf("calls: %d %d\n", function(1), data[2]);

  struct seen after = holds((void *)function);
  printf("iterate: library code %d, library data %d, libraries %d, more were added %d\n", after.found, holds(data).found, after.with_libraries, after.adds > before.adds);

  about("a library function", (void *)function);
  about("library data", data);
  about("inside library data", data + 2);
  about("a program function", (void *)in_main);
  about("program data", &in_main_data);
  about("the heap", malloc(16));
  about("nothing", 0);

  struct link_map *map = 0;
  int got = dlinfo(one, RTLD_DI_LINKMAP, &map);
  printf("linkmap: %d %s\n", got, map ? base(map->l_name) : "(none)");
  printf("linkmap chain reaches two: ");
  for (; map; map = map->l_next) if (strstr(map->l_name, "two.so")) break;
  printf("%d\n", map != 0);
  char origin[4096];
  got = dlinfo(one, RTLD_DI_ORIGIN, origin);
  printf("origin: %d, a folder %d\n", got, origin[0] == '/');

  printf("noload of one loaded is it: %d\n", dlopen("./one.so", RTLD_NOW | RTLD_NOLOAD) == one);
  void *absent = dlopen("./none.so", RTLD_NOW | RTLD_NOLOAD);
  printf("noload of one not there: %d\n", absent != 0);
  absent = dlopen("./none.so", RTLD_NOW);
  const char *why = dlerror();
  printf("opening it says %d\n", !absent && why && strstr(why, "none.so") != 0);
  void *no_symbol = dlsym(one, "no_such_thing");
  why = dlerror();
  printf("missing symbol: %d, says %d\n", no_symbol != 0, why && strstr(why, "no_such_thing") != 0);
  printf("dlopen(0) finds the program: %d\n", dlsym(dlopen(0, RTLD_NOW), "in_main") == (void *)in_main);
  printf("default finds the library: %d\n", dlsym(RTLD_DEFAULT, "one_function") == (void *)function);
  printf("libc by name: %d, libm by name: %d\n", dlsym(dlopen(LIBC_SO, RTLD_NOW), "strlen") != 0, dlsym(dlopen(LIBM_SO, RTLD_NOW), "cos") != 0);
  printf("dlvsym: %d\n", dlvsym(dlopen(LIBC_SO, RTLD_NOW), "strlen", "GLIBC_2.2.5") != 0 || dlsym(one, "one_function") != 0);
  int (*next)(const char *) = (int (*)(const char *))dlsym(one, "ask_next");
  printf("next strlen from a library: %d\n", next("four"));

  int (*bump)(void) = (int (*)(void))dlsym(one, "bump");
  int here = bump();
  pthread_t t;
  void *there;
  pthread_create(&t, 0, thread, (void *)bump);
  pthread_join(t, &there);
  printf("thread local in a library: %d %d %d\n", here, (int)(long)there, bump());
  printf("close: %d %d\n", dlclose(two), dlclose(one));
  return 0;
}

#endif
