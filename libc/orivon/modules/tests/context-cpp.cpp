// getcontext written ::getcontext, as C++ libraries do (Boost.Context), and the return through it.
#include <cstdio>
#include <ucontext.h>

static ucontext_t back, work;

static void body() {
  std::puts("inside");
  ::swapcontext(&work, &back);
}

int main() {
  static char stack[64 * 1024];
  std::printf("getcontext %d\n", ::getcontext(&work));
  work.uc_stack.ss_sp = stack;
  work.uc_stack.ss_size = sizeof stack;
  work.uc_link = &back;
  ::makecontext(&work, body, 0);
  std::printf("swap %d\n", ::swapcontext(&back, &work));
  std::puts("back");
  volatile int times = 0;
  ucontext_t here;
  ::getcontext(&here);
  std::printf("here %d\n", times);
  if (times++ < 2) ::setcontext(&here);
  return 0;
}
