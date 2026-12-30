// build: fork
// limit: 100
// args: 30 400
// covers: f:read f:write f:pread f:pwrite f:lseek f:ftruncate f:fstat f:mmap f:fsync o:O_APPEND
// Files that are read a few bytes at a time while the program, another descriptor, a thread, a mapping or a child writes them, each answer held
// to what the bytes have to be. `read-and-written [seeds] [steps]`.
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

#define MOST 200000
static unsigned char is[MOST], got[MOST];
static long size, at[3];
static int fd[3], seed, step, wrong;
static unsigned long state;
static unsigned rnd(unsigned n) { state = state * 6364136223846793005ul + 1442695040888963407ul; return (unsigned)(state >> 33) % n; }
static void bad(const char *what, long a, long b) { if (wrong++ < 5) printf("seed %d step %d: %s %ld %ld (size %ld) errno %d\n", seed, step, what, a, b, size, errno); }
static void put(long from, const unsigned char *data, long n) {
  if (from > size) memset(is + size, 0, from - size);
  memcpy(is + from, data, n);
  if (from + n > size) size = from + n;
}
static void same(const char *what, long from, long n, long r) {
  long want = from >= size ? 0 : size - from < n ? size - from : n;
  if (r != want) bad(what, r, want);
  else if (memcmp(got, is + from, want)) bad(what, from, -1);
}
static void *reads(void *arg) { long *a = arg; a[2] = pread(fd[0], got, a[1], a[0]); return 0; }

int main(int argc, char **argv) {
  int seeds = argc > 1 ? atoi(argv[1]) : 30, steps = argc > 2 ? atoi(argv[2]) : 400;
  for (seed = 1; seed <= seeds; seed++) {
    state = seed * 7919; size = 0; at[0] = at[1] = at[2] = 0;
    char name[32], other[32]; sprintf(name, "f%d", seed); sprintf(other, "g%d", seed);
    fd[0] = open(name, O_CREAT | O_TRUNC | O_RDWR, 0644); fd[1] = open(name, O_RDONLY); fd[2] = open(name, O_RDWR | O_APPEND);
    int named = 1;
    unsigned char data[5000];
    for (step = 0; step < steps; step++) {
      int d = rnd(3); long n = rnd(10) ? rnd(60) + 1 : rnd(5000) + 1, from = rnd(size + 200);
      for (long i = 0; i < n; i++) data[i] = rnd(256);
      if (size + n + 200 > MOST) { if (ftruncate(fd[0], 100)) bad("cut", 0, 0); size = 100; }
      switch (rnd(24)) {
        case 0: case 1: case 2: case 3: same("read", at[d], n, read(fd[d], got, n)); at[d] += at[d] >= size ? 0 : size - at[d] < n ? size - at[d] : n; break;
        case 4: case 5: case 6: same("pread", from, n, pread(fd[d], got, n, from)); break;
        case 7: case 8: case 9: { long r = lseek(fd[d], from, SEEK_SET); if (r != from) bad("seek", r, from); at[d] = from; break; }
        case 10: { long r = lseek(fd[d], 0, SEEK_END); if (r != size) bad("seek to the end", r, size); at[d] = size; break; }
        case 11: { long r = lseek(fd[d], 0, SEEK_CUR); if (r != at[d]) bad("place", r, at[d]); break; }
        case 12: case 13: case 14: if (write(fd[0], data, n) != n) bad("write", n, 0); put(at[0], data, n); at[0] += n; break;
        case 15: case 16: if (pwrite(fd[0], data, n, from) != n) bad("pwrite", n, from); put(from, data, n); break;
        case 17: if (write(fd[2], data, n) != n) bad("append", n, 0); put(size, data, n); at[2] = size; break;
        case 18: if (rnd(3) == 0) { if (ftruncate(fd[0], from)) bad("cut", from, 0); if (from > size) memset(is + size, 0, from - size); size = from; } break;
        case 19: { struct stat s; if (fstat(fd[d], &s) || s.st_size != size) bad("size", s.st_size, size); break; }
        case 20: { // A child writes, by a descriptor it shares and by one of its own, and ends.
          if (rnd(8)) break;
          pid_t child = fork();
          if (child == 0) { int own = open(named ? name : other, O_RDWR); int ok = write(fd[0], data, n) == n && (own < 0 || pwrite(own, data, 1, 0) == 1); _exit(ok ? own < 0 : 9); }
          int status; waitpid(child, &status, 0);
          if (WEXITSTATUS(status) != 0) bad("child", WEXITSTATUS(status), status);
          put(at[0], data, n); at[0] += n; put(0, data, 1); break;
        }
        case 21: { // A mapping writes.
          if (rnd(4) || size == 0) break;
          unsigned char *map = mmap(0, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd[0], 0);
          if (map == MAP_FAILED) { bad("mmap", size, 0); break; }
          long to = rnd(size); if (memcmp(map, is, size)) bad("mapped", size, 0);
          map[to] = is[to] = data[0]; same("read of a mapped file", to, 1, pread(fd[1], got, 1, to)); munmap(map, size); break;
        }
        case 22: { pthread_t t; long a[3] = {from, n, 0}; pthread_create(&t, 0, reads, a); pthread_join(t, 0); same("read in a thread", from, n, a[2]); break; }
        case 23: if (rnd(2)) { if (fsync(fd[0])) bad("fsync", 0, 0); } else if (rnd(3) == 0) { if (rename(named ? name : other, named ? other : name)) bad("rename", 0, 0); named = !named; } break;
      }
    }
    int again = open(named ? name : other, O_RDONLY); same("the whole, opened again", 0, MOST, read(again, got, MOST)); close(again);
    unlink(named ? name : other); same("the whole, without a name", 0, MOST, pread(fd[0], got, MOST, 0));
    for (int i = 0; i < 3; i++) close(fd[i]);
  }
  printf("%d seeds of %d steps, %d wrong\n", seeds, steps, wrong);
  return wrong != 0;
}
