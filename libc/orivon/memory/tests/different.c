// build: eh
// covers: f:membarrier f:mprotect f:mmap f:madvise f:shmat o:PROT_NONE o:PROT_EXEC
// linux: no, what the table says is unlike Linux: protections are not enforced and membarrier offers no command
// Each sentence of the table that says a call behaves differently, held to the letter.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/membarrier.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <unistd.h>

#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")

int main(void) {
  long P = sysconf(_SC_PAGESIZE);
  OK("membarrier offers no command", membarrier(MEMBARRIER_CMD_QUERY, 0) == 0);
  errno = 0; OK("and refuses one", membarrier(MEMBARRIER_CMD_GLOBAL, 0) == -1 && errno == EINVAL);
  volatile char *a = mmap(NULL, P, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  a[0] = 1; OK("write to a read-only map goes through", a[0] == 1);
  OK("mprotect none answers 0", mprotect((void *)a, P, PROT_NONE) == 0);
  a[1] = 2; OK("write after PROT_NONE goes through", a[1] == 2);
  OK("mprotect exec answers 0", mprotect((void *)a, P, PROT_READ | PROT_EXEC) == 0 && a[1] == 2);
  int fd = open("different.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  write(fd, "file", 4); ftruncate(fd, P);
  char *p = mmap(NULL, P, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);
  memcpy(p, "mine", 4);
  OK("madvise dontneed on a private file map answers 0", madvise(p, P, MADV_DONTNEED) == 0);
  OK("and the changes are kept", !memcmp(p, "mine", 4));
  unlink("different.tmp");
  int id = shmget(IPC_PRIVATE, P, IPC_CREAT | 0600);
  char *s = shmat(id, NULL, 0);
  OK("attach", s != (void *)-1);
  char *t = shmat(id, NULL, 0);
  OK("twice gives one address", t == s);
  errno = 0; OK("another address is EINVAL", shmat(id, (void *)((size_t)s + 0x1000000), 0) == (void *)-1 && errno == EINVAL);
  shmdt(t); shmdt(s);
  char *r = shmat(id, NULL, SHM_RDONLY);
  r[0] = 7; OK("SHM_RDONLY stops no write", r[0] == 7);
  shmdt(r); shmctl(id, IPC_RMID, NULL);
  return 0;
}
