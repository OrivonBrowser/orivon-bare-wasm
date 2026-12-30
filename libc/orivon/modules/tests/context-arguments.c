// makecontext with more arguments than ucontext_t holds: every one arrives, from the context's own stack.
// covers: h:ucontext.h
#include <stdio.h>
#include <stdlib.h>
#include <ucontext.h>

static ucontext_t back, work;
static char stack[65536];

static void nine(int a, int b, int c, int d, int e, int f, int g, int h, int i) {
  printf("nine %d %d %d %d %d %d %d %d %d\n", a, b, c, d, e, f, g, h, i);
}

static void many(int a, int b, int c, int d, int e, int f, int g, int h, int i, int j, int k, int l, int m, int n, int o, int p,
                 int q, int r, int s, int t, int u, int v, int w, int x, int y, int z, int aa, int bb, int cc, int dd, int ee,
                 int ff, int gg) {
  int sum = a + b + c + d + e + f + g + h + i + j + k + l + m + n + o + p + q + r + s + t + u + v + w + x + y + z + aa + bb + cc +
            dd + ee + ff + gg;
  printf("thirty-three: first %d, ninth %d, last %d, sum %d\n", a, i, gg, sum);
}

static void make(void) {
  if (getcontext(&work)) exit(1);
  work.uc_stack.ss_sp = stack;
  work.uc_stack.ss_size = sizeof stack;
  work.uc_link = &back;
}

int main(void) {
  make();
  makecontext(&work, (void (*)(void))nine, 9, 1, 2, 3, 4, 5, 6, 7, 8, -9);
  swapcontext(&back, &work);
  make();
  makecontext(&work, (void (*)(void))many, 33, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23,
              24, 25, 26, 27, 28, 29, 30, 31, 32, 33);
  swapcontext(&back, &work);
  if (swapcontext(&back, &back) == 0) puts("a context swapped with itself goes on");
  return 0;
}
