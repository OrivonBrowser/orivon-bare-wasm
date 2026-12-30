// build: fork
// flags: -lpthread
// covers: f:fork f:waitpid f:pthread_create f:posix_spawn
// limit: 60
// fork, vfork's kind and new threads while another thread computes and makes no call.
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __wasm__
__attribute__((export_name("__orivon_shared_always"))) void __orivon_shared_always(void) {}
#endif
atomic_int busy, stop; _Atomic long turns;
static void *compute(void *a) { busy = 1; while (!stop) turns++; return a; }
static void *nothing(void *a) { return (char *)a + 1; }
static int hits; static void hit(int s) { hits++; }
extern char **environ;
int main(int c, char **v) {
  if (c > 1) return 9;
  setvbuf(stdout, 0, _IOLBF, 0);
  pthread_t t; pthread_create(&t, 0, compute, 0);
  while (!busy) usleep(1000);
  int right = 0;
  for (int i = 0; i < 10; i++) {
    pid_t p = fork();
    if (p == 0) { pthread_t u; void *r; pthread_create(&u, 0, nothing, (void *)(long)i); pthread_join(u, &r); _exit((int)(long)r); }
    int s; right += waitpid(p, &s, 0) == p && WIFEXITED(s) && WEXITSTATUS(s) == i + 1;
  }
  printf("forked %d\n", right);
  right = 0;
  for (int i = 0; i < 30; i++) { pthread_t u; void *r; pthread_create(&u, 0, nothing, (void *)(long)i); pthread_join(u, &r); right += (long)r == i + 1; }
  printf("threads %d\n", right);
  char *m = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  printf("mapped %d\n", m != MAP_FAILED);
  if (fork() == 0) { m[5] = 7; _exit(0); }
  wait(0); printf("shared %d\n", m[5]); munmap(m, 1 << 20);
  char *args[] = { v[0], "child", 0 }; pid_t p; int s;
  int e = posix_spawn(&p, "/proc/self/exe", 0, 0, args, environ); waitpid(p, &s, 0);
  printf("spawned %d %d\n", e, WEXITSTATUS(s));
  signal(SIGUSR1, hit); raise(SIGUSR1); pthread_kill(t, SIGUSR1);
  printf("handled here %d\n", hits >= 1);
  long before = turns; usleep(20000); printf("still computing %d\n", turns > before);
  stop = 1; pthread_join(t, 0); puts("end"); return 0;
}
