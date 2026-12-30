// covers: l:27 f:posix_spawn f:waitpid f:pthread_create
// limit: 400
// linux: no, the numbers are this host's to keep up
#define _GNU_SOURCE
#include <fcntl.h>
#include <pthread.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <time.h>
extern char **environ;
static void *quick(void *a) { char *p = malloc(10000); memset(p, 1, 10000); free(p); return a; }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0);
  if (argc > 1 && !strcmp(argv[1], "child")) return 7;
  int programs = argc > 1 ? atoi(argv[1]) : 300, threads = argc > 2 ? atoi(argv[2]) : 5000;
  int fd0 = open("/dev/null", O_RDONLY); close(fd0);
  double s = now(); int bad = 0;
  for (int i = 0; i < programs; i++) {
    int p[2]; char b[8]; pipe(p); pid_t pid; char *av[] = {"c", "child", 0};
    posix_spawn_file_actions_t fa; posix_spawn_file_actions_init(&fa); posix_spawn_file_actions_adddup2(&fa, p[1], 3);
    int r = posix_spawn(&pid, "/proc/self/exe", &fa, 0, av, environ); int st = 0;
    if (r || waitpid(pid, &st, 0) != pid || WEXITSTATUS(st) != 7) bad++;
    posix_spawn_file_actions_destroy(&fa); close(p[0]); close(p[1]);
    if (i % (programs / 10) == programs / 10 - 1) { fprintf(stderr, "programs %d %.1f s\n", i + 1, now() - s); s = now(); }
  }
  printf("programs bad %d\n", bad);
  s = now(); bad = 0;
  for (int i = 0; i < threads; i++) {
    pthread_t t; void *v; if (pthread_create(&t, 0, quick, (void *)(long)i) || pthread_join(t, &v) || v != (void *)(long)i) bad++;
    if (i % (threads / 10) == threads / 10 - 1) { fprintf(stderr, "threads %d %.1f s\n", i + 1, now() - s); s = now(); }
  }
  printf("threads bad %d\n", bad);
  int f = open("/dev/null", O_RDONLY); printf("descriptors back %d\n", f == fd0);
  return 0;
}
