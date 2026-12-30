// A loaded library in a forked child: its data is the child's own copy, it can be loaded anew there, and popen works beside it.
// build: forkpic
// lib: one two
// covers: f:dlopen f:dlsym f:dlclose f:popen f:pclose
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef LIB_one
__thread int tl = 5;
int count = 1;
int bump(void) { return ++count * 100 + ++tl; }
#elif defined LIB_two
int other(void) { return 7; }
#else
static void status(pid_t c) {
  int st;
  waitpid(c, &st, 0);
  printf("child %d %d\n", WIFEXITED(st), WIFEXITED(st) ? WEXITSTATUS(st) : -1);
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  void *h = dlopen("./one.so", RTLD_NOW);
  if (!h) { printf("%s\n", dlerror()); return 1; }
  int (*bump)(void) = (int (*)(void))dlsym(h, "bump");
  printf("parent %d\n", bump());
  pid_t c = fork();
  if (!c) {
    printf("in child %d\n", bump());
    void *t = dlopen("./two.so", RTLD_NOW);
    int (*other)(void) = t ? (int (*)(void))dlsym(t, "other") : 0;
    printf("child loads %d\n", other ? other() : -1);
    _exit(3);
  }
  status(c);
  printf("parent after %d\n", bump());
  void *t = dlopen("./two.so", RTLD_NOW);
  printf("parent loads %d\n", t ? ((int (*)(void))dlsym(t, "other"))() : -1);
  FILE *p = popen("echo beside", "r");
  char l[32] = "";
  fgets(l, sizeof l, p);
  printf("popen %s %d\n", l, pclose(p));
  dlclose(t);
  return 0;
}
#endif
