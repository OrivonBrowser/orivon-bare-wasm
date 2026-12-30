// build: fork
// A program that names what shares and has one thread takes the arena at its first mapping, keeping all it had.
// covers: f:fork f:ftruncate f:shmdt
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <unistd.h>
#define SAY(x) printf("%s %d\n", #x, (int)(x))
static int global;
static int deep(int n) {
  int here = n;
  if (n) return deep(n - 1) + here;
  int id = shmget(IPC_PRIVATE, 4096, 0600);
  int *s = shmat(id, NULL, 0);
  SAY(s != (void *)-1);
  if (fork() == 0) { *s = 11; _exit(0); }
  wait(NULL);
  int seen = *s; SAY(seen); SAY(shmdt(s)); shmctl(id, IPC_RMID, NULL);
  return 0;
}
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  char *kept = strdup("kept across the switch"); global = 5;
  SAY(deep(20));
  shm_unlink("/named-later");
  int fd = shm_open("/named-later", O_CREAT | O_RDWR, 0600);
  SAY(ftruncate(fd, 4096));
  int *m = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  if (fork() == 0) { m[0] = 9; _exit(0); }
  wait(NULL);
  SAY(m[0]); SAY(global); puts(kept);
  shm_unlink("/named-later");
  return 0;
}
