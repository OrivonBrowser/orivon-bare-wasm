// build: pic
// flags: -rdynamic
// lib: extra
// dlopen(0) finds the program's own main, and a library's names once it is opened with RTLD_GLOBAL.
// covers: f:dlsym
#ifdef LIB_extra
int extra_value = 7;
#else
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>

int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IONBF, 0);
  void *self = dlopen(0, RTLD_LAZY);
  printf("opened: %d\n", self != 0);
  void *found = dlsym(self, "main");
  printf("main found: %d, the same function: %d\n", found != 0, found == (void *)main);
  printf("another name: %d\n", dlsym(self, "no_such_name") != 0);
  char path[512];
  snprintf(path, sizeof path, "./extra.so");
  void *local = dlopen(path, RTLD_LAZY | RTLD_LOCAL);
  printf("local: %d, seen by the program's handle: %d\n", local != 0, dlsym(self, "extra_value") != 0);
  void *global = dlopen(path, RTLD_LAZY | RTLD_GLOBAL);
  int *value = dlsym(self, "extra_value");
  printf("global: %d, seen: %d, value: %d\n", global != 0, value != 0, value ? *value : 0);
  int closed = dlclose(self);
  printf("the program's handle closes: %d\n", closed);
  return 0;
}
#endif
