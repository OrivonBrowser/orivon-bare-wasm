// A library linked with -lc, as libtool links every one. It takes its C library from the program, as on Linux: memory
// one side allocates the other frees, and both write to the same streams.
// build: forkpic
// lib: named
// libflags: -lc -lm -lpthread
// covers: f:dlerror
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef LIB_named

char **make(int n) {
  char **all = malloc(n * sizeof *all);
  for (int i = 0; i < n; i++) all[i] = strdup("made by the library");
  static int told;
  if (!told++) printf("library wrote\n");
  return all;
}
void take(char **all, int n) {
  for (int i = 0; i < n; i++) free(all[i]);
  free(all);
}

#else

int main(void) {
  void *library = dlopen("./named.so", RTLD_NOW);
  if (!library) { puts(dlerror()); return 1; }
  char **(*make)(int) = (char **(*)(int))dlsym(library, "make");
  void (*take)(char **, int) = (void (*)(char **, int))dlsym(library, "take");
  for (int round = 0; round < 50; round++) {
    char **theirs = make(200);
    for (int i = 0; i < 200; i++) free(theirs[i]);
    free(theirs);
    char **mine = malloc(200 * sizeof *mine);
    for (int i = 0; i < 200; i++) mine[i] = strcpy(malloc(8 + i), "program");
    take(mine, 200);
    if (round == 0) printf("program wrote\n");
  }
  puts("done");
  return 0;
}

#endif
