// covers: f:pipe f:read f:write f:fork
// build: fork
// limit: 400
// args: 2000
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
// MiB through one pipe to another process, every byte checked by its place.
static unsigned char b[1 << 17];
int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0);
  long mib = argc > 1 ? atol(argv[1]) : 2000; uint64_t total = (uint64_t)mib << 20;
  int p[2]; if (pipe(p)) return 1;
  struct timespec s, e; clock_gettime(CLOCK_MONOTONIC, &s);
  if (fork() == 0) {
    close(p[0]);
    for (uint64_t at = 0; at < total;) { uint32_t *w = (uint32_t *)b; for (size_t i = 0; i < sizeof b / 4; i++) w[i] = (uint32_t)(at / 4 + i);
      size_t done = 0; while (done < sizeof b) { long k = write(p[1], b + done, sizeof b - done); if (k <= 0) _exit(1); done += k; } at += sizeof b; }
    _exit(0);
  }
  close(p[1]);
  uint64_t at = 0, bad = 0; long k; static unsigned char r[1 << 16]; size_t have = 0;
  while ((k = read(p[0], r + have, sizeof r - have)) > 0) {
    have += k; size_t words = have / 4; uint32_t *w = (uint32_t *)r;
    for (size_t i = 0; i < words; i++) bad += w[i] != (uint32_t)(at / 4 + i);
    at += words * 4; have -= words * 4; memmove(r, r + words * 4, have);
  }
  int st; wait(&st); clock_gettime(CLOCK_MONOTONIC, &e);
  fprintf(stderr, "%.0f MB/s\n", at / 1e6 / (e.tv_sec - s.tv_sec + (e.tv_nsec - s.tv_nsec) / 1e9));
  printf("all %d bad %llu status %d\n", at == total, (unsigned long long)bad, WEXITSTATUS(st));
  return 0;
}
