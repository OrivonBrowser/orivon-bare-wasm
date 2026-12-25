// A conservative collector reads the stack for pointers to what is still used, in the program and in a library: with
// --spill-pointers, which a build with libraries and fork takes too, it finds one that only a local holds.
// build: forkpic
// build-env: WASIXCC_WASM_OPT_FLAGS=--spill-pointers
// lib: holder
// flags: -fno-omit-frame-pointer
#include <dlfcn.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef LIB_holder

// Keeps the only pointer to its memory in a local across the call that looks for it.
int hold(int (*look)(uintptr_t)) {
  char *mine = malloc(48);
  mine[0] = 'l';
  int found = look(~(uintptr_t)mine);
  found += mine[0] == 'l';
  free(mine);
  return found;
}

#else

static char *volatile base;

// Whether the word whose complement is given lies anywhere on the stack, registers included.
__attribute__((noinline)) static int look(uintptr_t complement) {
  jmp_buf registers;
  setjmp(registers);
  volatile char here = 0;
  uintptr_t low = (uintptr_t)&here < (uintptr_t)&registers ? (uintptr_t)&here : (uintptr_t)&registers;
  for (uintptr_t at = (low + 3) & ~(uintptr_t)3; at < (uintptr_t)base; at += 4)
    if (~*(volatile uintptr_t *)at == complement)
      return 1;
  return 0;
}

__attribute__((noinline)) static int own(void) {
  char *mine = malloc(32);
  mine[0] = 'p';
  int found = look(~(uintptr_t)mine);
  found += mine[0] == 'p';
  free(mine);
  return found;
}

int main(void) {
  setvbuf(stdout, NULL, _IOLBF, 0);
  char mark;
  base = &mark + 1;
  printf("program %d\n", own());
  void *handle = dlopen("./holder.so", RTLD_NOW);
  int (*hold)(int (*)(uintptr_t)) = (int (*)(int (*)(uintptr_t)))dlsym(handle, "hold");
  printf("library %d\n", hold(look));
  pid_t child = fork();
  if (child == 0) {
    printf("child %d %d\n", own(), hold(look));
    _exit(0);
  }
  waitpid(child, NULL, 0);
  return 0;
}

#endif
