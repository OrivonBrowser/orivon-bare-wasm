// build: fork
// What a process waiting for its children reads of them right after it woke them: awake until they have answered, and
// the segment's attach count once they sleep again. Also getcwd's order of refusals.
// covers: f:fgets f:fork f:getrandom
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/random.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHILDREN 6

static void nothing(int signal) { (void)signal; }

static char state_of(pid_t pid) {
  char path[64], line[256] = "";
  snprintf(path, sizeof path, "/proc/%d/stat", (int)pid);
  FILE *file = fopen(path, "r");
  if (!file) return '?';
  if (!fgets(line, sizeof line, file)) line[0] = 0;
  fclose(file);
  char *end = strrchr(line, ')');
  return end ? end[2] : '?';
}

static void settle(const pid_t *children) {
  for (int i = 0; i < CHILDREN; i++)
    while (state_of(children[i]) != 'S') usleep(1000);
}

static void attached(int id, const char *when) {
  struct shmid_ds about;
  shmctl(id, IPC_STAT, &about);
  printf("%s: %d\n", when, (int)about.shm_nattch);
}

static void refused(const char *what, long answer) {
  printf("getcwd %s: %s\n", what, answer >= 0 ? "given" : errno == ERANGE ? "ERANGE" : errno == EFAULT ? "EFAULT" : "another");
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  struct sigaction action = {.sa_handler = nothing};
  sigaction(SIGUSR1, &action, NULL);
  sigset_t block, none;
  sigemptyset(&none);
  sigemptyset(&block);
  sigaddset(&block, SIGUSR1);
  sigprocmask(SIG_BLOCK, &block, NULL);

  int id = shmget(IPC_PRIVATE, 4096, IPC_CREAT | 0600);
  pid_t children[CHILDREN];
  for (int i = 0; i < CHILDREN; i++) {
    if (!(children[i] = fork())) {
      sigsuspend(&none);
      void *at = shmat(id, NULL, 0);
      sigsuspend(&none);
      shmdt(at);
      sigsuspend(&none);
      _exit(0);
    }
  }
  settle(children);
  attached(id, "before");
  for (int i = 0; i < CHILDREN; i++) kill(children[i], SIGUSR1);
  settle(children);
  attached(id, "after shmat");
  for (int i = 0; i < CHILDREN; i++) kill(children[i], SIGUSR1);
  settle(children);
  attached(id, "after shmdt");
  for (int i = 0; i < CHILDREN; i++) kill(children[i], SIGUSR1);
  for (int i = 0; i < CHILDREN; i++) waitpid(children[i], NULL, 0);
  char *held = shmat(id, NULL, 0);
  static unsigned char resident[4];
  int past = mincore(held, SIZE_MAX - (uintptr_t)held + 65536, resident);
  printf("mincore past the last address: %s\n", past && errno == ENOMEM ? "ENOMEM" : "another");
  shmdt(held);
  char byte;
  printf("getrandom with an unknown flag: %s\n", getrandom(&byte, 1, 0x100) < 0 && errno == EINVAL ? "EINVAL" : "another");
  printf("getrandom from both pools: %s\n", getrandom(&byte, 1, GRND_RANDOM | 4) < 0 && errno == EINVAL ? "EINVAL" : "another");
  shmctl(id, IPC_RMID, NULL);

  char room[PATH_MAX];
  refused("no buffer, too small", syscall(SYS_getcwd, NULL, 1));
  refused("no buffer, large", syscall(SYS_getcwd, NULL, sizeof room));
  refused("no room", syscall(SYS_getcwd, room, 0));
  refused("whole", syscall(SYS_getcwd, room, sizeof room));
  return 0;
}
