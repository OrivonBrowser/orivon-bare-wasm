// build: fork
// linux: no, a processor runs the bytes written and loads this computer's libraries, which here only WebAssembly may
// What the table says does not work, fails as it says: no code made while running, no x86 path, no system library.
// covers: l:2 l:3 l:4
#define _GNU_SOURCE
#include <dlfcn.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
  // A processor test a program makes at build time takes the plain C path: no x86 or ARM name is defined.
#if defined(__x86_64__) || defined(__i386__) || defined(__aarch64__) || defined(__arm__)
  puts("path assembly");
#else
  puts("path plain C");
#endif
  static const unsigned char ret42[] = {0xb8, 42, 0, 0, 0, 0xc3};
  unsigned char *p = mmap(0, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  printf("mmap exec %d\n", p != MAP_FAILED);
  memcpy(p, ret42, sizeof ret42);
  printf("mprotect exec %d\n", mprotect(p, 4096, PROT_READ | PROT_EXEC));
  fflush(stdout);
  pid_t c = fork();
  if (!c) { int (*f)(void) = (int (*)(void))(void *)p; volatile int v = f(); printf("ran %d\n", v); _exit(0); }
  int st = 0; waitpid(c, &st, 0);
  printf("calling it: signaled %d, a memory signal %d\n", WIFSIGNALED(st) != 0, WIFSIGNALED(st) && (WTERMSIG(st) == SIGSEGV || WTERMSIG(st) == SIGILL));
  const char *names[] = {"libGL.so.1", "libssl.so.3", "/usr/lib/x86_64-linux-gnu/libz.so.1"};
  for (int i = 0; i < 3; i++) { void *h = dlopen(names[i], RTLD_NOW); const char *e = dlerror(); printf("dlopen %d handle %d error %d\n", i, h != 0, e != 0); }
  return 0;
}
