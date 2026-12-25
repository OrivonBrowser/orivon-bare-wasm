// flags: -Wl,--dynamic-list=libc/orivon/linux/tests/dynamic-list.syms
// A program linked with a list of symbols to export, as Mosquitto's broker is, links and runs.
#include <stdio.h>
int main(void) {
  puts("linked");
  return 0;
}
