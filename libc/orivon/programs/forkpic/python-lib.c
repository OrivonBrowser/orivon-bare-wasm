// A library of ours for ctypes: calls in, a callback out, data, and a structure by pointer and by value.
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int counter = 40;
struct pair { int a; double b; };

int add(int a, int b) { return a + b; }
double pair_sum(struct pair p) { return p.a + p.b; }
void pair_fill(struct pair *p) { p->a = 6; p->b = 0.5; }
int apply(int (*f)(int), int x) { return f(x) + counter; }
int bump(void) { return ++counter; }
void shout(const char *s, char *out) { size_t i; for (i = 0; s[i]; i++) out[i] = s[i] - 32 * (s[i] >= 'a'); out[i] = 0; }
// Forks inside the library and calls back on both sides.
int fork_and_call(int (*f)(int), int x) {
  pid_t child = fork();
  if (child == 0) _exit(f(x) & 0x7f);
  int status = 0;
  waitpid(child, &status, 0);
  return WEXITSTATUS(status) * 1000 + f(x + 1);
}
