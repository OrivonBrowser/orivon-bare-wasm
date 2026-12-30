// dladdr in a statically linked program: the address is found or not, and there is no symbol name.
// covers: f:dladdr
// linux: no, a statically linked glibc program warns about dlopen's family: what the table says is written by hand
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
int shown(void) { return 1; }
int main(void) {
  Dl_info i; int x; memset(&i, 0, sizeof i);
  int r = dladdr((void *)shown, &i);
  printf("function name %s\n", r && i.dli_sname ? i.dli_sname : "none");
  r = dladdr(NULL, &i); printf("null %d\n", r);
  printf("still runs %d\n", shown());
  return 0;
}
