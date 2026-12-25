// A library built for the computer's own processor is not loaded: only WebAssembly is.
// build: pic
// linux: no, a Linux library of this computer would load there
#include <dlfcn.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(void) {
  char file[] = "/tmp/table-native-XXXXXX";
  int fd = mkstemp(file);
  // The first bytes of every ELF library.
  write(fd, "\177ELF\2\1\1\0\0\0\0\0\0\0\0\0\3\0\76\0", 20);
  close(fd);
  void *library = dlopen(file, RTLD_NOW);
  printf("a native library %s\n", library ? "loads" : "is refused");
  printf("the reason is told %d\n", !library && dlerror() != 0);
  unlink(file);
  return 0;
}
