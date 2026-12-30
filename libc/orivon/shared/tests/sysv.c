// build: fork
// covers: f:ftok f:getpid f:getuid f:read f:shmat f:shmctl f:shmdt f:shmget f:write
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <unistd.h>
#define SAY(x) printf("%s %d\n", #x, (int)(x))
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  key_t key = 0x4f52 + 1;
  int id = shmget(key, 100000, IPC_CREAT | IPC_EXCL | 0600);
  SAY(id >= 0);
  SAY(shmget(key, 100000, IPC_CREAT | IPC_EXCL | 0600) == -1 && errno == EEXIST);
  SAY(shmget(key, 1, 0) == id);
  SAY(shmget(key, 200000, 0) == -1 && errno == EINVAL);
  SAY(shmget(key + 9, 100, 0) == -1 && errno == ENOENT);
  SAY(shmget(IPC_PRIVATE, 0, 0600) == -1 && errno == EINVAL);
  char *p = shmat(id, NULL, 0);
  SAY(p != (char *)-1);
  SAY(p[0] == 0 && p[99999] == 0);
  struct shmid_ds ds;
  SAY(shmctl(id, IPC_STAT, &ds));
  SAY(ds.shm_segsz == 100000); SAY(ds.shm_nattch); SAY(ds.shm_cpid == getpid()); SAY(ds.shm_lpid == getpid());
  SAY((ds.shm_perm.mode & 0777) == 0600); SAY(ds.shm_perm.uid == getuid()); SAY(ds.shm_atime > 0); SAY(ds.shm_dtime == 0);
  strcpy(p, "from the parent");
  pid_t child = fork();
  if (child == 0) {
    shmctl(id, IPC_STAT, &ds); SAY(ds.shm_nattch);
    SAY(strcmp(p, "from the parent") == 0);
    strcpy(p, "from the child");
    char *q = shmat(id, NULL, SHM_RDONLY);
    SAY(q != (char *)-1 && strcmp(q, "from the child") == 0);
    SAY(shmdt(q));
    _exit(3);
  }
  int status; waitpid(child, &status, 0);
  SAY(WEXITSTATUS(status));
  printf("parent reads: %s\n", p);
  shmctl(id, IPC_STAT, &ds); SAY(ds.shm_nattch); SAY(ds.shm_lpid == child); SAY(ds.shm_dtime > 0);
  SAY(shmctl(id, IPC_RMID, NULL));
  SAY(shmget(key, 1, 0) == -1 && errno == ENOENT);
  shmctl(id, IPC_STAT, &ds); SAY((ds.shm_perm.mode & 01000) != 0);
  strcpy(p, "still there");
  printf("after RMID: %s\n", p);
  SAY(shmdt(p));
  SAY(shmctl(id, IPC_STAT, &ds) == -1 && errno == EINVAL);
  SAY(shmdt(p) == -1 && errno == EINVAL);
  SAY(shmat(id, NULL, 0) == (void *)-1 && errno == EINVAL);
  int kernel_reads[2]; pipe(kernel_reads);
  int again = shmget(IPC_PRIVATE, 65536, 0600);
  char *r = shmat(again, NULL, 0);
  write(kernel_reads[1], "into shared", 12);
  SAY(read(kernel_reads[0], r, 12) == 12);
  printf("%s\n", r);
  SAY(write(kernel_reads[1], r, 4) == 4);
  shmctl(again, IPC_RMID, NULL);
  SAY(ftok("/proc/none/here", 'a') == -1 && errno == ENOENT);
  return 0;
}
