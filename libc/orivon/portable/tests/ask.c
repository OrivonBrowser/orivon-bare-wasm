// The headers that talk to the computer: ports (an ordinary user is refused), the numbers of the calls, sets of processors.
#include <asm/unistd.h>
#include <errno.h>
#include <sched.h>
#include <stdio.h>
#include <string.h>
#include <sys/io.h>
#include <sys/reg.h>
#include <sys/syscall.h>
#include <unistd.h>

#define TRY(what, call) do { errno = 0; int got = (call); printf("%-12s %d %s\n", what, got, got ? strerror(errno) : ""); } while (0)

int main(void) {
  TRY("ioperm on", ioperm(0x80, 1, 1));
  TRY("ioperm off", ioperm(0x80, 1, 0));
  TRY("ioperm far", ioperm(65536, 1, 1));
  TRY("iopl 3", iopl(3));
  TRY("iopl 0", iopl(0));
  TRY("iopl 4", iopl(4));
  printf("getpid by number %d\n", syscall(__NR_getpid) == getpid());
  cpu_set_t a, b, c;
  CPU_ZERO(&a); CPU_ZERO(&b);
  CPU_SET(0, &a); CPU_SET(3, &a); CPU_SET(3, &b); CPU_SET(5, &b);
  CPU_AND(&c, &a, &b); printf("and %d %d\n", CPU_COUNT(&c), CPU_ISSET(3, &c) != 0);
  CPU_OR(&c, &a, &b); printf("or %d\n", CPU_COUNT(&c));
  CPU_XOR(&c, &a, &b); printf("xor %d equal %d %d\n", CPU_COUNT(&c), CPU_EQUAL(&a, &b) != 0, CPU_EQUAL(&a, &a) != 0);
  CPU_CLR(3, &a); printf("cleared %d %d\n", CPU_ISSET(3, &a) != 0, CPU_COUNT(&a));
  cpu_set_t *many = CPU_ALLOC(1000);
  CPU_ZERO_S(CPU_ALLOC_SIZE(1000), many);
  CPU_SET_S(900, CPU_ALLOC_SIZE(1000), many);
  printf("of a thousand %d %d\n", CPU_COUNT_S(CPU_ALLOC_SIZE(1000), many), CPU_ISSET_S(900, CPU_ALLOC_SIZE(1000), many) != 0);
  CPU_FREE(many);
  return 0;
}
