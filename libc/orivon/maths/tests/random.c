// The pseudo-random generators give the sequences glibc gives, and the kernel's bytes come whole with their limits.
// build: fork
// native: -m32 -msse2 -mfpmath=sse
// covers: f:rand f:srand f:rand_r f:random f:srandom f:initstate f:setstate f:drand48 f:erand48 f:lrand48 f:nrand48 f:mrand48 f:jrand48 f:srand48 f:seed48 f:lcong48 f:getrandom f:getentropy f:arc4random f:arc4random_buf f:arc4random_uniform
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/wait.h>
#include <unistd.h>
static const char *en(int e) { return !e ? "0" : e == EINVAL ? "EINVAL" : e == ERANGE ? "ERANGE" : e == EDOM ? "EDOM" : e == ENOMEM ? "ENOMEM" : e == ESRCH ? "ESRCH" : e == EILSEQ ? "EILSEQ" : e == EFAULT ? "EFAULT" : e == EIO ? "EIO" : e == ENOSYS ? "ENOSYS" : e == E2BIG ? "E2BIG" : e == ENOENT ? "ENOENT" : "other"; }

static void show(const char *t, long (*f)(void), int n) { printf("%s", t); for (int i = 0; i < n; i++) printf(" %ld", f()); putchar('\n'); }
static long r_(void) { return rand(); }
static long sum(long (*f)(void), int n) { unsigned long h = 0; while (n--) h = h * 1000003 + (unsigned long)f(); return (long)h; }

static int differs(const unsigned char *p, size_t n) { int seen[256] = { 0 }, k = 0; for (size_t i = 0; i < n; i++) if (!seen[p[i]]++) k++; return k; }

static void *th(void *arg) {
  unsigned char *p = arg; int bad = 0;
  for (int i = 0; i < 200; i++) { if (getrandom(p, 64, 0) != 64) bad++; arc4random_buf(p + 64, 64); if (getentropy(p + 128, 64)) bad++; (void)arc4random(); (void)random(); }
  return (void *)(intptr_t)bad;
}

int main(void) {
  show("rand unseeded", r_, 8);
  const unsigned seeds[] = { 0, 1, 2, 42, 0x7fffffffu, 0x80000000u, 0xffffffffu, 123456789u };
  for (unsigned i = 0; i < 8; i++) { srand(seeds[i]); printf("seed %u:", seeds[i]); show("", r_, 6); srand(seeds[i]); printf("sum %ld\n", sum(r_, 100000)); srandom(seeds[i]); show(" random", random, 6); }
  printf("RAND_MAX %d\n", RAND_MAX);
  for (unsigned i = 0; i < 8; i++) { unsigned st = seeds[i]; printf("rand_r %u:", seeds[i]); for (int k = 0; k < 6; k++) printf(" %d", rand_r(&st)); printf(" state %u\n", st); }
  /* initstate with every size class, setstate back and forth */
  static char a[256], b[256], c[8], d[32], e[64], f[128];
  struct { char *p; size_t n; } st[] = { { c, 8 }, { d, 32 }, { e, 64 }, { f, 128 }, { a, 256 }, { b, 200 } };
  for (int i = 0; i < 6; i++) { char *old = initstate(7 + i, st[i].p, st[i].n); printf("init %zu old=%d", st[i].n, old != 0); show("", random, 8); printf("sum %ld\n", sum(random, 5000)); }
  char *was = setstate(d); printf("setstate was b=%d", was == b); show("", random, 6);
  was = setstate(c); printf("setstate was d=%d", was == d); show("", random, 6);
  setstate(a); show("a again", random, 6);
  errno = 0; static char tiny[8]; char *r = initstate(1, tiny, 7); printf("initstate 7 null=%d errno=%s\n", r == 0, en(errno));
  srandom(5); show("after srandom", random, 4); srand(5); show("rand is random", r_, 4);

  /* the 48-bit family */
  show("lrand48 unseeded", lrand48, 4);
  const long s48[] = { 0, 1, -1, 12345, 0x7fffffff, 0x100000001L };
  for (int i = 0; i < 6; i++) {
    srand48(s48[i]); printf("srand48 %ld:", s48[i]);
    for (int k = 0; k < 2; k++) printf(" %.17g", drand48());
    for (int k = 0; k < 2; k++) printf(" %ld", lrand48());
    for (int k = 0; k < 2; k++) printf(" %ld", mrand48());
    putchar('\n');
  }
  unsigned short x[3] = { 1, 2, 3 };
  { double d[2]; long n[2], j[2];
    for (int k = 0; k < 2; k++) d[k] = erand48(x);
    printf("erand48 %.17g %.17g %u %u %u\n", d[0], d[1], x[0], x[1], x[2]);
    for (int k = 0; k < 2; k++) n[k] = nrand48(x);
    printf("nrand48 %ld %ld %u %u %u\n", n[0], n[1], x[0], x[1], x[2]);
    for (int k = 0; k < 2; k++) j[k] = jrand48(x);
    printf("jrand48 %ld %ld %u %u %u\n", j[0], j[1], x[0], x[1], x[2]); }
  unsigned short sd[3] = { 0x330e, 0xabcd, 0x1234 }, *old = seed48(sd); printf("seed48 old %u %u %u\n", old[0], old[1], old[2]);
  show("after seed48", lrand48, 4);
  unsigned short q[7] = { 11, 22, 33, 5, 0, 0, 7 }; lcong48(q); show("lcong48", lrand48, 6); printf("%.17g\n", drand48());
  unsigned short y[3] = { 9, 9, 9 }; double ey = erand48(y); printf("erand48 under lcong48 %.17g %ld\n", ey, nrand48(y));
  srand48(1); show("srand48 restores a and c", lrand48, 4);

  /* kernel bytes */
  static unsigned char big[1 << 20];
  errno = 0; printf("getrandom 0: %zd errno %s\n", getrandom(big, 0, 0), en(errno));
  printf("getrandom 1: %zd\n", getrandom(big, 1, 0));
  printf("getrandom 256: %zd nonblock %zd random %zd\n", getrandom(big, 256, 0), getrandom(big, 256, GRND_NONBLOCK), getrandom(big, 256, GRND_RANDOM));
  memset(big, 0, sizeof big); ssize_t n = getrandom(big, sizeof big, 0); printf("getrandom 1MiB: whole=%d values=%d last=%d\n", n == (ssize_t)sizeof big, differs(big, sizeof big), differs(big + sizeof big - 4096, 4096) > 200);
  errno = 0; n = getrandom(big, 16, 0x100); printf("bad flag %zd errno=%s\n", n, en(errno));
  errno = 0; n = getrandom(big, 16, GRND_INSECURE | GRND_RANDOM); printf("insecure+random %zd errno=%s\n", n, en(errno));
  errno = 0; n = getrandom((void *)-64, 16, 0); printf("bad pointer %zd errno=%s\n", n, en(errno));
  memset(big, 0, 512); errno = 0; int g = getentropy(big, 256); printf("getentropy 256: %d values=%d rest=%d\n", g, differs(big, 256) > 100, differs(big + 256, 256) == 1);
  errno = 0; g = getentropy(big, 257); printf("getentropy 257: %d errno=%s\n", g, en(errno));
  errno = 0; g = getentropy(big, 0); printf("getentropy 0: %d errno=%s\n", g, en(errno));
  errno = 0; g = getentropy((void *)-64, 16); printf("getentropy bad: %d errno=%s\n", g, en(errno));
  memset(big, 0, sizeof big); arc4random_buf(big, sizeof big); printf("arc4random_buf values=%d tail=%d\n", differs(big, sizeof big), differs(big + sizeof big - 4096, 4096) > 200);
  memset(big, 7, 16); arc4random_buf(big, 0); printf("arc4random_buf 0 keeps %d\n", big[0]);
  unsigned long ones[32] = { 0 }; for (int i = 0; i < 20000; i++) { uint32_t v = arc4random(); for (int k = 0; k < 32; k++) ones[k] += (v >> k) & 1; }
  int even = 1; for (int k = 0; k < 32; k++) if (ones[k] < 9000 || ones[k] > 11000) even = 0; printf("arc4random bits even=%d\n", even);
  const uint32_t ub[] = { 0, 1, 2, 3, 10, 1000, 0x80000000u, 0x80000001u, 0xffffffffu };
  for (int i = 0; i < 9; i++) { int in = 1; uint32_t max = 0; for (int k = 0; k < 3000; k++) { uint32_t v = arc4random_uniform(ub[i]); if (v > max) max = v; if (ub[i] < 2 ? v != 0 : v >= ub[i]) in = 0; } printf("uniform %u in=%d wide=%d\n", ub[i], in, ub[i] < 2 || max >= ub[i] / 2); }
  pthread_t t[4]; static unsigned char tb[4][192]; int bad = 0;
  for (int i = 0; i < 4; i++) pthread_create(&t[i], 0, th, tb[i]);
  for (int i = 0; i < 4; i++) { void *v; pthread_join(t[i], &v); bad += (int)(intptr_t)v; }
  printf("threads bad=%d distinct=%d\n", bad, memcmp(tb[0], tb[1], 192) && memcmp(tb[2], tb[3], 192) && memcmp(tb[0] + 64, tb[1] + 64, 64));
  /* a child draws its own kernel bytes, and keeps the parent's pseudo-random state */
  srandom(99); (void)random(); fflush(stdout); int fd[2]; if (pipe(fd)) return 1;
  pid_t p = fork();
  if (p == 0) { long v[3]; v[0] = random(); v[1] = arc4random(); unsigned long z; getrandom(&z, sizeof z, 0); v[2] = (long)z; write(fd[1], v, sizeof v); _exit(0); }
  long cv[3] = { 0 }; read(fd[0], cv, sizeof cv); waitpid(p, 0, 0); long pr = random(), pa = arc4random(); unsigned long z; getrandom(&z, sizeof z, 0);
  printf("child: same random=%d same arc4=%d same getrandom=%d\n", cv[0] == pr, cv[1] == pa, cv[2] == (long)z);
  return 0;
}
