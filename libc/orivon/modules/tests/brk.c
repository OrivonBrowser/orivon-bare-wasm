// sbrk and brk by any number of bytes, up and down, and beside malloc.
// covers: f:sbrk f:syscall
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  char *start = sbrk(0);
  char *a = sbrk(10);
  printf("first is the break: %d\n", a == start);
  char *b = sbrk(100);
  printf("one piece: %d\n", b == a + 10 && (char *)sbrk(0) == a + 110);
  memset(a, 1, 110);
  void *heap = malloc(1 << 20);
  memset(heap, 2, 1 << 20);
  char *c = sbrk(5 << 20);
  printf("the break goes on after malloc: %d\n", c >= b + 100);
  memset(c, 3, 5 << 20);
  printf("malloc and the break do not share: %d %d\n", ((char *)heap)[0], c[0]);
  char *top = sbrk(-(5 << 20));
  printf("down: %d\n", top == c + (5 << 20) && sbrk(0) == c);
  char *again = sbrk(4096);
  printf("up again reads zero: %d\n", again == c && c[0] == 0 && c[4095] == 0);
  int result = brk(a + 10);
  printf("brk down: %d, now %d\n", result, sbrk(0) == a + 10);
  result = brk(a + 200000);
  printf("brk up: %d, now %d\n", result, sbrk(0) == a + 200000);
  a[199999] = 4;
  result = brk((void *)1000);
  printf("brk below the start: %d, unmoved %d\n", result, sbrk(0) == a + 200000);
  errno = 0;
  printf("too much: %d\n", sbrk(0x7fffffff) == (void *)-1 && errno == ENOMEM);
  // The raw call answers where the break is after it, and no error.
  char *now = sbrk(0);
  errno = 0;
  long raw = syscall(SYS_brk, now + 100);
  // Asked of the call itself: the C library of Linux keeps its own note of the break.
  printf("syscall up: %d %d\n", raw == (long)(now + 100), syscall(SYS_brk, 0) == (long)(now + 100));
  raw = syscall(SYS_brk, (void *)1000);
  printf("syscall refused: %d, errno %d\n", raw == (long)(now + 100), errno);
  return 0;
}
