// build: eh
// limit: 120
// covers: f:shmget f:shmdt f:shmctl f:shm_open f:shm_unlink f:mmap f:munmap
// Shared memory given back is there again: forty times 64 MiB, more in all than one site may hold at once.
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <unistd.h>

__attribute__((export_name("__orivon_shared_always"))) void __orivon_shared_always(void) {}
#define SZ (64u << 20)
#define TIMES 40

static int use(char *p) { if (p[0] || p[SZ - 1]) return 0; p[0] = 1; p[SZ - 1] = 2; return 1; }

int main(void) {
  int i;
  for (i = 0; i < TIMES; i++) {
    int id = shmget(IPC_PRIVATE, SZ, IPC_CREAT | 0600);
    char *p = id < 0 ? (char *)-1 : shmat(id, NULL, 0);
    if (p == (char *)-1 || !use(p) || shmdt(p) || shmctl(id, IPC_RMID, NULL)) break;
  }
  printf("shmget, attach, detach, remove: %d of %d\n", i, TIMES);
  for (i = 0; i < TIMES; i++) {
    int id = shmget(IPC_PRIVATE, SZ, IPC_CREAT | 0600);
    char *p = id < 0 ? (char *)-1 : shmat(id, NULL, 0);
    if (p == (char *)-1 || !use(p) || shmctl(id, IPC_RMID, NULL) || shmdt(p)) break;
  }
  printf("removed while attached: %d of %d\n", i, TIMES);
  for (i = 0; i < TIMES; i++) {
    shm_unlink("/quota");
    int fd = shm_open("/quota", O_CREAT | O_EXCL | O_RDWR, 0600);
    if (fd < 0 || ftruncate(fd, SZ)) break;
    char *p = mmap(NULL, SZ, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (p == MAP_FAILED || !use(p) || shm_unlink("/quota") || munmap(p, SZ)) break;
  }
  printf("shm_open, map, unlink, unmap: %d of %d\n", i, TIMES);
  for (i = 0; i < TIMES; i++) {
    char *p = mmap(NULL, SZ, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED || !use(p) || munmap(p, SZ)) break;
  }
  printf("shared anonymous map and unmap: %d of %d\n", i, TIMES);
  return 0;
}
