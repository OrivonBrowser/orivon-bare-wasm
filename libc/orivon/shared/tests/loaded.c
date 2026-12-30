// build: pic
// lib: plugin
// covers: f:dlerror
#include <dlfcn.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <spawn.h>
#include <unistd.h>
#define SAY(x) printf("%s %d\n", #x, (int)(x))
extern char **environ;
#if defined(LIB_plugin)
void fill(char *at, atomic_int *count) { strcpy(at, "written by a library"); atomic_fetch_add(count, 1); }
#else
int main(int argc, char **argv) {
  setvbuf(stdout, NULL, _IONBF, 0);
  int id = shmget(0x4f52 + 2, 65536, IPC_CREAT | 0600);
  char *p = shmat(id, NULL, 0);
  SAY(p != (char *)-1);
  void *lib = dlopen("./plugin.so", RTLD_NOW);
  SAY(lib != NULL);
  if (!lib) { puts(dlerror()); return 1; }
  void (*fill)(char *, atomic_int *) = (void (*)(char *, atomic_int *))dlsym(lib, "fill");
  fill(p + 8, (atomic_int *)p);
  if (argc > 1) return 0;
  pid_t child; char *args[] = { argv[0], "child", NULL };
  fflush(stdout);
  // Said once the child has ended, so that the lines of the two come in one order.
  int spawned = posix_spawn(&child, "/proc/self/exe", NULL, NULL, args, environ);
  int status; waitpid(child, &status, 0);
  SAY(spawned); SAY(status); SAY(atomic_load((atomic_int *)p)); printf("%s\n", p + 8);
  shmctl(id, IPC_RMID, NULL);
  return 0;
}
#endif
