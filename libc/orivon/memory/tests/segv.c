// build: eh
// covers: l:9
// linux: no, a 32-bit program's out of bounds access; Linux faults on every bad pointer, the table says which ones are seen here
// "A bad pointer usually reads or writes without a fault; a trap runs the handler once, then ends."
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static void h(int s) {
  char m[] = "handler ran: SIGSEGV\n";
  if (s == SIGSEGV) write(1, m, sizeof m - 1);
}

int main(void) {
  signal(SIGSEGV, h);
  signal(SIGBUS, h);
  volatile char *low = (char *)8;
  *low = 1;
  puts("a low bad pointer wrote without a fault");
  fflush(stdout);
  volatile char *far = (char *)0xfffffff0u;
  *far = 1;
  puts("went on after a trap");
  return 0;
}
