// linux: no, this computer is 64-bit; the lines are what 32-bit Linux answers (built with -m32)
// flags: -fno-builtin
// limit: 90
// Big blocks: 3 GiB held in blocks of 1 GiB, ENOMEM past what 32 bits hold with the program going on, and memory that
// malloc or mmap gave back is there for the other. Only the ends of a block are written, so a small computer runs it.
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#define GIB ((size_t)1 << 30)
#define PART ((size_t)700 << 20)
static volatile size_t most = 0x7ffff000u, past = 0x80000000u;
static int ends(unsigned char *p, size_t n) { p[0] = 1; p[n - 1] = 2; return p[0] + p[n - 1] == 3; }
static void *map(size_t n) { void *m = mmap(0, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); return m == MAP_FAILED ? 0 : m; }
static const char *say(void *p) { return p ? "made" : errno == ENOMEM ? "ENOMEM" : "another error"; }
// At least `want` of them: the last can need what a chunk's own header takes, which only a nearly full memory notices.
static void blocks(const char *what, int mapped, size_t size, int want) {
  unsigned char *block[8]; int made = 0;
  for (; made < 6; made++) { errno = 0; block[made] = mapped ? map(size) : malloc(size); if (!block[made] || !ends(block[made], size)) break; }
  int error = errno;
  void *small = malloc(100);
  printf("%s: %d or more %d, then %s, a small block %d\n", what, want, made >= want, made < 6 && error == ENOMEM ? "ENOMEM" : "no refusal", small != 0);
  free(small);
  for (int i = 0; i < made; i++) if (mapped) munmap(block[i], size); else free(block[i]);
}
static void *worker(void *arg) {
  for (int i = 0; i < 200; i++) { void *m = map(1 << 20), *p = malloc(3 << 20); if (m) { ends(m, 1 << 20); munmap(m, 1 << 20); } free(p); }
  return arg;
}
int main(int argc, char **argv) {
  setvbuf(stdout, NULL, _IONBF, 0);
  // A program of its own, whose memory has held nothing yet.
  if (argc > 1) { blocks("malloc of 1 GiB", 0, GIB, 3); return 0; }
  extern char **environ;
  char *again[] = { "memory-big", "fresh", NULL };
  pid_t pid; int status;
  if (posix_spawn(&pid, "/proc/self/exe", NULL, NULL, again, environ) == 0) waitpid(pid, &status, 0);
  errno = 0; unsigned char *m = map(most); printf("mmap of just under 2 GiB: %s\n", say(m));
  if (m) { printf("both ends: %d\n", ends(m, most)); munmap(m, most); }
  blocks("malloc after mmap", 0, PART, 3);
  blocks("mmap after malloc", 1, PART, 2);
  blocks("malloc again", 0, PART, 3);
  pthread_t t[4];
  for (int i = 0; i < 4; i++) pthread_create(&t[i], 0, worker, 0);
  for (int i = 0; i < 4; i++) pthread_join(t[i], 0);
  blocks("mmap after threads", 1, PART, 2);
  puts("done");
  return 0;
}
