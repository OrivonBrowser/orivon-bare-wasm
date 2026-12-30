// Names POSIX puts in limits.h and sys/stat.h that programs compile against.
// covers: h:limits.h h:sys/stat.h
// flags: -D_XOPEN_SOURCE=700
#include <limits.h>
#include <stdio.h>
#include <sys/stat.h>

int main(void) {
  struct stat st = {0};
  printf("bc %d %d %d %d\n", BC_BASE_MAX, BC_DIM_MAX, BC_SCALE_MAX, BC_STRING_MAX);
  printf("kinds %d %d %d\n", S_TYPEISMQ(&st), S_TYPEISSEM(&st), S_TYPEISSHM(&st));
  return 0;
}
