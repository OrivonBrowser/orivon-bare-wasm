// covers: f:mprotect f:mlock f:mlockall f:mmap f:shmat
// build: fork
// What the library does otherwise than Linux is never said on the program's stderr, nor in a file that has its number.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static void ask(void) {
  size_t page = 65536;
  char *p = mmap(0, 4 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  errno = 77;
  printf("guard page %d errno %d\n", mprotect(p, page, PROT_NONE), errno);
  printf("read only %d\n", mprotect(p + page, page, PROT_READ));
  printf("executable %d\n", mprotect(p + 2 * page, page, PROT_READ | PROT_WRITE | PROT_EXEC) == 0);
  printf("mapped executable %d\n", mmap(0, page, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0) != MAP_FAILED);
  printf("locked %d %d\n", mlock(p + 2 * page, page), mlock2(p + 2 * page, page, MLOCK_ONFAULT));
  int all = mlockall(MCL_CURRENT);
  printf("all locked %d\n", all == 0 || errno == ENOMEM || errno == EPERM);
  munlockall();

  int f = open("shared.txt", O_RDWR | O_CREAT | O_TRUNC, 0600);
  ftruncate(f, 3 * page);
  char *one = mmap(0, page, PROT_READ, MAP_SHARED, f, 0), *two = mmap(0, page, PROT_READ | PROT_WRITE, MAP_SHARED, f, page);
  printf("file shared %d %d\n", one != MAP_FAILED, two != MAP_FAILED);
  if (two != MAP_FAILED) two[0] = 'x';
  // A second view at an address of its own, which may be refused here and is not an error of this test.
  mmap(p + 3 * page, page, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, f, page);
  // The descriptor's own number for something else, as a daemon closes all it has.
  close(f);
  if (one != MAP_FAILED) munmap(one, page);

  int id = shmget(IPC_PRIVATE, page, IPC_CREAT | 0600);
  void *at = shmat(id, 0, SHM_RDONLY);
  printf("segment read only %d\n", at != (void *)-1);
  shmdt(at);
  shmctl(id, IPC_RMID, 0);
}

int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IONBF, 0);
  if (argc > 1) { ask(); return 0; }
  // Each is said once for a program, so the file is looked at first.
  int kept = dup(2), log = open("stderr.txt", O_RDWR | O_CREAT | O_TRUNC, 0600);
  dup2(log, 2);
  ask();
  struct stat s;
  fstat(2, &s);
  printf("the program's stderr has %lld bytes\n", (long long)s.st_size);

  // With no descriptor 2 at all, and with a pipe nobody reads there: a line written to it would end the program.
  int ends[2];
  for (int round = 0; round < 2; round++) {
    pid_t child = fork();
    if (child == 0) {
      if (round == 0) close(2);
      else { pipe(ends); dup2(ends[1], 2); close(ends[1]); close(ends[0]); }
      execl("/proc/self/exe", argv[0], "again", (char *)0);
      _exit(9);
    }
    int status;
    waitpid(child, &status, 0);
    printf("round %d %s %d\n", round, WIFSIGNALED(status) ? "signal" : "exit", WIFSIGNALED(status) ? WTERMSIG(status) : WEXITSTATUS(status));
  }
  dup2(kept, 2);
  return 0;
}
