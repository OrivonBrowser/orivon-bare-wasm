// How a program asks what the processor can do. Here there is no x86 processor to ask: every answer is no, so the program
// takes its plain path. Linux says yes to some of these on an x86 computer, so the expected output is written by hand.
// linux: no, the answers are those of the computer's own processor
// wasm: --config=%/x86.cfg
#include <cpuid.h>
#include <stdio.h>

int main(void) {
  unsigned a = 1, b = 1, c = 1, d = 1;
  int known = __get_cpuid(1, &a, &b, &c, &d);
  printf("cpuid leaf %d: %u %u %u %u, highest %u\n", known, a, b, c, d, __get_cpuid_max(0, 0));
  __builtin_cpu_init();
  printf("sse2 %d avx2 %d\n", __builtin_cpu_supports("sse2") != 0, __builtin_cpu_supports("avx2") != 0);
  return 0;
}
