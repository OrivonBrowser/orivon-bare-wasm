// A limit on the address space or the data size makes malloc, mmap and sbrk answer ENOMEM, and lifting it lets them go on.
// covers: f:sbrk f:setrlimit
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

static int fill(void) {
  // Volatile, or the compiler leaves out allocations that are only freed.
  void *volatile held[64];
  int n = 0;
  while (n < 64 && (held[n] = malloc(16 << 20))) n++;
  int said = *(volatile int *)&errno; // read afresh: a compiler may assume malloc leaves errno alone
  for (int i = 0; i < n; i++) free(held[i]);
  return n < 64 && said == ENOMEM;
}

static void try(int resource, const char *name) {
  struct rlimit before, low;
  getrlimit(resource, &before);
  low = before;
  low.rlim_cur = 256 << 20;
  printf("%s set %d\n", name, setrlimit(resource, &low));
  printf("%s malloc stops with ENOMEM %d\n", name, fill());
  void *map = mmap(0, 512 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  printf("%s mmap refused %d\n", name, map == MAP_FAILED && errno == ENOMEM);
  errno = 0;
  printf("%s sbrk refused %d\n", name, sbrk(512 << 20) == (void *)-1 && errno == ENOMEM);
  setrlimit(resource, &before);
  void *volatile again = malloc(300 << 20);
  printf("%s lifted %d\n", name, again != 0);
  free(again);
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  try(RLIMIT_AS, "as");
  try(RLIMIT_DATA, "data");
  return 0;
}
