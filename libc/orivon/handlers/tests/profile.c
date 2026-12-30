// A sampling profiler: SIGPROF every millisecond while the program computes, writes, allocates; the program's answers stay right, setitimer(2).
// limit: 120
// covers: f:setitimer f:getitimer f:sigaction f:sigaltstack
#include "t.h"
#include <stdint.h>

static volatile sig_atomic_t samples, nested, off, in;
static char *alt;
static volatile int where, seen[5];
static void sample(int s, siginfo_t *si, void *ctx) {
  int e = errno;
  char here;
  if (in++) nested++;
  if (&here < alt || &here >= alt + 65536) off++;
  if (!ctx) off++;
  seen[where]++;
  samples++;
  in--;
  errno = e;
}
static uint32_t crc(const unsigned char *p, size_t n) { uint32_t c = ~0u; while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xedb88320 & -(c & 1)); } return ~c; }
static int cmp(const void *a, const void *b) { int x = *(int *)a, y = *(int *)b; return x < y ? -1 : x > y; }

int main(void) {
  alt = malloc(65536);
  stack_t ss = {.ss_sp = alt, .ss_size = 65536};
  sigaltstack(&ss, 0);
  struct sigaction sa;
  memset(&sa, 0, sizeof sa);
  sa.sa_sigaction = sample; sa.sa_flags = SA_SIGINFO | SA_RESTART | SA_ONSTACK;
  sigaction(SIGPROF, &sa, 0);
  every(ITIMER_PROF, 1000, 1);
  static unsigned char buf[1 << 16];
  static int v[20000];
  for (size_t i = 0; i < sizeof buf; i++) buf[i] = i * 7;
  uint32_t c = crc(buf, sizeof buf); int differs = 0, unsorted = 0, lost = 0, short_ = 0;
  /* each kind of work until it was sampled twenty times */
#define WORK(k) for (where = k; seen[k] < 20; )
  WORK(0) differs += crc(buf, sizeof buf) != c;
  WORK(1) { static unsigned x = 1; for (int i = 0; i < 20000; i++) v[i] = (x = x * 1103515245 + 12345) >> 1; qsort(v, 20000, sizeof *v, cmp); for (int i = 1; i < 20000; i++) unsorted += v[i - 1] > v[i]; }
  WORK(2) for (int r = 0; r < 6000; r++) { char *p = malloc(r % 3000 + 1); if (!p) { lost++; continue; } p[0] = 1; p = realloc(p, 4000); if (p[0] != 1) lost++; free(p); }
  FILE *f = tmpfile();
  WORK(3) { int n; rewind(f); for (int r = 0; r < 10000; r++) fprintf(f, "%d\n", r); rewind(f); for (int r = 0; r < 10000; r++) if (fscanf(f, "%d", &n) != 1 || n != r) short_++; }
  fclose(f);
  int p[2]; pipe(p);
  WORK(4) { char b[512]; for (int r = 0; r < 500; r++) { if (write(p[1], buf, 512) != 512) short_++; if (read(p[0], b, 512) != 512 || memcmp(b, buf, 512)) short_++; } }
  struct itimerval was; getitimer(ITIMER_PROF, &was);
  every(ITIMER_PROF, 0, 0);
  SAY("crc %08x differs %d unsorted %d lost %d short %d", c, differs, unsorted, lost, short_);
  SAY("samples %d, nested %d, elsewhere than its stack %d, interval %ld", samples >= 100, (int)nested, (int)off, (long)was.it_interval.tv_usec);
  return 0;
}
