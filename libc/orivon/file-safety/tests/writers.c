// build: fork
// covers: f:pwrite f:pread f:write o:O_APPEND f:fork f:ftruncate f:truncate f:mmap f:rename f:unlink f:fstat
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define WRITERS 4
#define RECS 150

static int fails;
#define CHECK(what, ok) do { if (!(ok)) { fails++; printf("BAD %s errno=%d\n", what, errno); } else printf("ok %s\n", what); } while (0)

/* A record: writer, number, length, then bytes that follow from them. */
static int make(unsigned char *b, int w, int n) {
  int len = 16 + (w * 977 + n * 131) % 3000;
  if (n % 7 == 0) len = 16 + n % 40;
  sprintf((char *)b, "%03d %05d %05d\n", w, n, len);
  for (int i = 16; i < len; i++) b[i] = (unsigned char)(w * 31 + n * 7 + i);
  return len;
}

/* Every record of the file whole, each writer's in order, none missing. */
static int verify(const char *path, int writers, int recs) {
  int fd = open(path, O_RDONLY);
  struct stat st;
  if (fd < 0 || fstat(fd, &st)) return 0;
  unsigned char *all = malloc(st.st_size + 1), want[4096];
  off_t got = 0;
  while (got < st.st_size) { ssize_t r = read(fd, all + got, st.st_size - got); if (r <= 0) break; got += r; }
  close(fd);
  int next[16] = {0}, ok = got == st.st_size;
  for (off_t at = 0; ok && at < got;) {
    int w, n, len;
    if (at + 16 > got || sscanf((char *)all + at, "%d %d %d", &w, &n, &len) != 3 || w < 0 || w >= writers || n != next[w] || at + len > got) { printf("broken at record w? offset %lld of %lld\n", (long long)at, (long long)got); ok = 0; break; }
    make(want, w, n);
    if (memcmp(want, all + at, len)) { printf("bytes of writer %d record %d differ\n", w, n); ok = 0; break; }
    next[w]++; at += len;
  }
  for (int w = 0; ok && w < writers; w++) if (next[w] != recs) { printf("writer %d has %d records\n", w, next[w]); ok = 0; }
  free(all);
  return ok;
}

static void appender(const char *path, int w) {
  int fd = open(path, O_WRONLY | O_APPEND);
  unsigned char b[4096];
  for (int n = 0; n < RECS; n++) { int len = make(b, w, n); if (write(fd, b, len) != len) _exit(1); }
  if (close(fd)) _exit(2);
}

static int reap(int n) {
  int bad = 0, s;
  for (int i = 0; i < n; i++) if (wait(&s) < 0 || !WIFEXITED(s) || WEXITSTATUS(s)) bad++;
  return bad == 0;
}

static int shared_fd;
static pthread_mutex_t none = PTHREAD_MUTEX_INITIALIZER;
static void *threaded(void *arg) {
  int w = (int)(long)arg;
  unsigned char b[4096];
  for (int n = 0; n < RECS; n++) { int len = make(b, w, n); if (write(shared_fd, b, len) != len) return (void *)1; }
  return 0;
}

int main(void) {
  (void)none;
  /* 1. processes appending to one file */
  close(open("append", O_CREAT | O_TRUNC | O_WRONLY, 0644));
  for (int w = 0; w < WRITERS; w++) if (fork() == 0) { appender("append", w); _exit(0); }
  CHECK("appenders end well", reap(WRITERS));
  CHECK("appended records all whole", verify("append", WRITERS, RECS));

  /* 2. threads writing one descriptor: the position is shared, nothing written over */
  shared_fd = open("shared", O_CREAT | O_TRUNC | O_WRONLY, 0644);
  pthread_t t[WRITERS];
  for (int w = 0; w < WRITERS; w++) pthread_create(&t[w], 0, threaded, (void *)(long)w);
  int tbad = 0; for (int w = 0; w < WRITERS; w++) { void *r; pthread_join(t[w], &r); if (r) tbad++; }
  close(shared_fd);
  CHECK("threads end well", !tbad);
  CHECK("one descriptor's records all whole", verify("shared", WRITERS, RECS));

  /* 3. a descriptor inherited across fork: one position */
  shared_fd = open("inherit", O_CREAT | O_TRUNC | O_WRONLY, 0644);
  for (int w = 0; w < WRITERS; w++) if (fork() == 0) { unsigned char b[4096]; for (int n = 0; n < RECS; n++) { int len = make(b, w, n); if (write(shared_fd, b, len) != len) _exit(1); } _exit(0); }
  CHECK("heirs end well", reap(WRITERS));
  close(shared_fd);
  CHECK("inherited descriptor's records all whole", verify("inherit", WRITERS, RECS));

  /* 4. processes writing their own blocks of one file */
  close(open("blocks", O_CREAT | O_TRUNC | O_WRONLY, 0644));
  for (int w = 0; w < WRITERS; w++) if (fork() == 0) {
    int fd = open("blocks", O_RDWR); unsigned char b[5000];
    for (int n = 99; n >= 0; n--) { memset(b, w * 100 + n, sizeof b); if (pwrite(fd, b, sizeof b, (off_t)(n * WRITERS + w) * sizeof b) != sizeof b) _exit(1); }
    _exit(0);
  }
  CHECK("block writers end well", reap(WRITERS));
  int fd = open("blocks", O_RDONLY); unsigned char b[5000]; int bad = 0;
  for (int n = 0; n < 100 * WRITERS; n++) { if (pread(fd, b, sizeof b, (off_t)n * sizeof b) != sizeof b) { bad++; continue; } unsigned char v = (n % WRITERS) * 100 + n / WRITERS; for (int i = 0; i < (int)sizeof b; i++) if (b[i] != v) { bad++; break; } }
  struct stat st; fstat(fd, &st);
  CHECK("every block is its writer's", !bad && st.st_size == 100 * WRITERS * 5000);
  close(fd);

  /* 5. small writes, then another process reads them when told */
  int go[2], back[2]; pipe(go); pipe(back);
  close(open("small", O_CREAT | O_TRUNC | O_WRONLY, 0644));
  if (fork() == 0) {
    int r = open("small", O_RDONLY); char c, buf[4096]; int wrong = 0;
    for (int round = 1; round <= 40; round++) {
      if (read(go[0], &c, 1) != 1) _exit(3);
      ssize_t n = pread(r, buf, sizeof buf, 0);
      if (n != round * 50) wrong++;
      else for (int i = 0; i < n; i++) if (buf[i] != 'a' + (i / 50) % 26) { wrong++; break; }
      write(back[1], "k", 1);
    }
    _exit(wrong != 0);
  }
  int s = open("small", O_WRONLY); char c;
  for (int round = 0; round < 40; round++) { char ch = 'a' + round % 26; for (int i = 0; i < 50; i++) if (write(s, &ch, 1) != 1) bad++; write(go[1], "g", 1); read(back[0], &c, 1); }
  close(s);
  CHECK("reader in another process sees every small write once told", reap(1));

  /* 6. one process, two descriptors: what was read ahead is not answered after a write */
  int a = open("two", O_CREAT | O_TRUNC | O_RDWR, 0644), d = open("two", O_RDWR);
  memset(b, 'x', sizeof b); write(a, b, sizeof b);
  char r10[10];
  pread(a, r10, 10, 0);
  pwrite(d, "NEW", 3, 1000);
  CHECK("write through one descriptor is read through the other", pread(a, r10, 3, 1000) == 3 && !memcmp(r10, "NEW", 3));
  ftruncate(d, 500);
  CHECK("cut through one is seen by the other", pread(a, r10, 10, 495) == 5 && pread(a, r10, 3, 1000) == 0);
  ftruncate(d, 2000);
  CHECK("grown again reads zeros", pread(a, r10, 10, 495) == 10 && !memcmp(r10, "xxxxx\0\0\0\0\0", 10) && pread(a, r10, 3, 1000) == 3 && !r10[0] && !r10[1] && !r10[2]);
  pwrite(d, "Z", 1, 100000);
  CHECK("a write past the end leaves zeros before", pread(a, r10, 5, 50000) == 5 && !r10[0] && !r10[4] && fstat(a, &st) == 0 && st.st_size == 100001);

  /* 7. shared mapping and the file are one */
  int m = open("map", O_CREAT | O_TRUNC | O_RDWR, 0644); ftruncate(m, 65536 * 2);
  char *p = mmap(0, 65536 * 2, PROT_READ | PROT_WRITE, MAP_SHARED, m, 0);
  CHECK("mapped", p != MAP_FAILED);
  memcpy(p + 70000, "mapped-store", 12);
  CHECK("a store is read back by read()", pread(m, r10, 6, 70000) == 6 && !memcmp(r10, "mapped", 6));
  pwrite(m, "written", 7, 100);
  CHECK("a write() shows in the mapping", !memcmp(p + 100, "written", 7));
  int other = open("map", O_RDONLY);
  memcpy(p + 9000, "third", 5);
  CHECK("another descriptor reads the store", pread(other, r10, 5, 9000) == 5 && !memcmp(r10, "third", 5));
  close(other);
  memcpy(p + 20000, "after-close", 11); close(m);
  msync(p, 65536 * 2, MS_SYNC); munmap(p, 65536 * 2);
  m = open("map", O_RDONLY);
  CHECK("stores made after close reach the file", pread(m, r10, 5, 20000) == 5 && !memcmp(r10, "after", 5));
  close(m);

  /* 8. replaced and removed files that are still open */
  int o = open("old", O_CREAT | O_TRUNC | O_RDWR, 0644); write(o, "the old one", 11);
  int nw = open("new", O_CREAT | O_TRUNC | O_WRONLY, 0644); write(nw, "the new", 7); close(nw);
  CHECK("rename over an open file", rename("new", "old") == 0);
  CHECK("the old descriptor reads the old bytes", pread(o, r10, 7, 0) == 7 && !memcmp(r10, "the old", 7));
  CHECK("old descriptor can still be written", pwrite(o, "OLD", 3, 4) == 3 && pread(o, r10, 7, 0) == 7 && !memcmp(r10, "the OLD", 7));
  CHECK("its link count is 0", fstat(o, &st) == 0 && st.st_nlink == 0 && st.st_size == 11);
  int q = open("old", O_RDONLY);
  CHECK("the name has the new bytes", read(q, r10, 10) == 7 && !memcmp(r10, "the new", 7));
  close(q); close(o);
  q = open("old", O_RDONLY);
  CHECK("closing the replaced one leaves the new", read(q, r10, 10) == 7);
  close(q);
  int u = open("gone", O_CREAT | O_TRUNC | O_RDWR, 0644); write(u, "bytes", 5); unlink("gone");
  int again = open("gone", O_CREAT | O_EXCL | O_RDWR, 0644); write(again, "OTHER", 5);
  CHECK("an unlinked file keeps its bytes", pread(u, r10, 5, 0) == 5 && !memcmp(r10, "bytes", 5));
  CHECK("and its new namesake its own", pread(again, r10, 5, 0) == 5 && !memcmp(r10, "OTHER", 5));
  close(u); close(again);
  CHECK("namesake still there", stat("gone", &st) == 0 && st.st_size == 5);
  printf("%d bad\n", fails);
  return fails != 0;
}
