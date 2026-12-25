// -fstack-protector ends a program that wrote over its frame.
// flags: -fstack-protector-all -O0
#include <stdio.h>
#include <string.h>

__attribute__((noinline)) static void smash(volatile int length) {
  char room[8];
  memset(room, 'x', length);
  __asm__ volatile("" : : "r"(room) : "memory");
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  smash(8);
  puts("within");
  smash(64);
  puts("not reached");
  return 0;
}
