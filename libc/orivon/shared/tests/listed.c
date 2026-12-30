// build: eh
// The System V objects a program made are lines of /proc/sysvipc, and its shared memory a line of /proc/self/maps.
// covers: f:fgets f:sscanf
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/shm.h>
#include <unistd.h>

// The first word after the key and the identifier: the mode, in octal. 0 when no line has this identifier.
static unsigned listed (const char *path, int id) {
  char line[512];
  FILE *file = fopen(path, "r");
  if (!file) return 0;
  unsigned mode = 0;
  while (fgets(line, sizeof line, file)) {
    long key, found;
    unsigned at;
    if (sscanf(line, "%ld %ld %o", &key, &found, &at) == 3 && found == id) mode = at & 0777;
  }
  fclose(file);
  return mode;
}

static int mapped (const char *what) {
  char line[512];
  FILE *file = fopen("/proc/self/maps", "r");
  int found = 0;
  while (file && fgets(line, sizeof line, file)) if (strstr(line, what)) found = 1;
  if (file) fclose(file);
  return found;
}

int main (void) {
  int shm = shmget(IPC_PRIVATE, 4096, IPC_CREAT | 0600);
  int sem = semget(IPC_PRIVATE, 2, IPC_CREAT | 0640);
  int msg = msgget(IPC_PRIVATE, IPC_CREAT | 0660);
  void *at = shmat(shm, NULL, 0);
  printf("made: %d\n", shm >= 0 && sem >= 0 && msg >= 0 && at != (void *) -1);
  printf("shm: %o\n", listed("/proc/sysvipc/shm", shm));
  printf("sem: %o\n", listed("/proc/sysvipc/sem", sem));
  printf("msg: %o\n", listed("/proc/sysvipc/msg", msg));
  printf("in maps: %d\n", mapped("/SYSV"));
  shmdt(at);
  shmctl(shm, IPC_RMID, NULL);
  semctl(sem, 0, IPC_RMID);
  msgctl(msg, IPC_RMID, NULL);
  printf("gone: %d %d %d\n", !listed("/proc/sysvipc/shm", shm), !listed("/proc/sysvipc/sem", sem), !listed("/proc/sysvipc/msg", msg));
  return 0;
}
