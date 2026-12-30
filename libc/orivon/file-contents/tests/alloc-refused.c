// What fallocate and posix_fallocate refuse: a descriptor that only reads, and a pipe.
// covers: f:fallocate f:posix_fallocate
#include "t.h"

int main(void) {
  put("f", "x");
  int ro = open("f", O_RDONLY), p[2];
  pipe(p);
  int r = posix_fallocate(ro, 0, 1);
  printf("posix_fallocate read only -> %s\n", r ? en(r) : "0");
  CK("fallocate read only", fallocate(ro, 0, 0, 1));
  CK("fallocate pipe", fallocate(p[1], 0, 0, 1));
  return 0;
}
