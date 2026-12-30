// System V shared memory attached by a library, in a program that never calls shmat itself: the program and its child
// see each other's writes.
// build: forkpic
// lib: keeper
// covers: f:dlerror
#include <dlfcn.h>
#include <stdio.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef LIB_keeper

int *attach(int *id) {
  *id = shmget(IPC_PRIVATE, 4096, IPC_CREAT | 0600);
  int *at = shmat(*id, 0, 0);
  if (at == (void *)-1) { perror("shmat"); return 0; }
  return at;
}
void drop(int id, int *at) {
  shmdt(at);
  shmctl(id, IPC_RMID, 0);
}

#else

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  void *library = dlopen("./keeper.so", RTLD_NOW);
  if (!library) { puts(dlerror()); return 1; }
  int *(*attach)(int *) = (int *(*)(int *))dlsym(library, "attach");
  void (*drop)(int, int *) = (void (*)(int, int *))dlsym(library, "drop");
  int id, *shared = attach(&id);
  if (!shared) return 1;
  *shared = 1;
  pid_t child = fork();
  if (child == 0) { *shared += 41; _exit(0); }
  waitpid(child, 0, 0);
  printf("shared: %d\n", *shared);
  drop(id, shared);
  return 0;
}

#endif
