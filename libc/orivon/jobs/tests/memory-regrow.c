// A mapping a little larger than one just given back fits under an address space limit that holds only one of them.
// covers: f:setrlimit
#include <stdio.h>
#include <sys/mman.h>
#include <sys/resource.h>

static int map(size_t length) {
  char *at = mmap(0, length, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (at == MAP_FAILED) return 0;
  int zeros = !at[0] && !at[length - 1];
  at[0] = at[length - 1] = 1;
  return munmap(at, length) == 0 && zeros;
}

int main(void) {
  struct rlimit limit = { 768 << 20, RLIM_INFINITY };
  printf("limit %d\n", setrlimit(RLIMIT_AS, &limit));
  for (int size = 448; size <= 640; size += 192) printf("%d MiB %d\n", size, map((size_t)size << 20));
  return 0;
}
