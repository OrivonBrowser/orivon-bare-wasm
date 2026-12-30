// build: eh
// limit: 60
// covers: f:mmap f:fcntl f:flock o:MAP_SHARED o:F_SETLKW o:F_SETLK
// Programs that map one file and take turns to store in it by a lock, as SQLite does with its index: each sees at once what the one
// before it stored, whichever kind of lock it is, and nothing is lost. The file itself then holds the same.
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
enum { TURNS = 100, PROGRAMS = 3, SIZE = 65536 };
struct shared { uint32_t count, last, seen[PROGRAMS], wrong; unsigned char page[4096]; };

static int take(int fd, const char *how, int on) {
  if (!strcmp(how, "flock")) return flock(fd, on ? LOCK_EX : LOCK_UN);
  struct flock l = { .l_type = on ? F_WRLCK : F_UNLCK, .l_whence = SEEK_SET, .l_start = 120, .l_len = 1 };
  if (!strcmp(how, "wait")) return fcntl(fd, F_SETLKW, &l);
  while (fcntl(fd, F_SETLK, &l)) { if (errno != EAGAIN && errno != EACCES) return -1; usleep(500); }
  return 0;
}

static int turn(const char *path, const char *how, int me) {
  int fd = open(path, O_RDWR);
  struct shared *s = mmap(0, SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  if (s == MAP_FAILED) { printf("mmap: %s\n", strerror(errno)); return 1; }
  for (int i = 0; i < TURNS; i++) {
    if (take(fd, how, 1)) { printf("lock: %s\n", strerror(errno)); return 1; }
    /* A page of one value: half of another's would show. */
    for (int k = 1; k < 4096; k++) if (s->page[k] != s->page[0]) { s->wrong++; break; }
    if ((unsigned char)s->count != s->page[0]) s->wrong++;
    s->count++; s->last = me; s->seen[me]++;
    memset(s->page, (unsigned char)s->count, 4096);
    if (take(fd, how, 0)) { printf("unlock: %s\n", strerror(errno)); return 1; }
  }
  return 0;
}

int main(int argc, char **argv) {
  if (argc > 1) return turn(argv[1], argv[2], atoi(argv[3]));
  static const char *const ways[] = { "wait", "try", "flock" };
  for (int w = 0; w < 3; w++) {
    int fd = open("shared", O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (ftruncate(fd, SIZE)) return 1;
    struct shared *s = mmap(0, SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    pid_t pids[PROGRAMS];
    for (int i = 0; i < PROGRAMS; i++) {
      char number[4]; snprintf(number, sizeof number, "%d", i);
      char *args[] = { argv[0], "shared", (char *)ways[w], number, 0 };
      int e = posix_spawn(&pids[i], "/proc/self/exe", 0, 0, args, environ);
      if (e) printf("spawn: %s\n", strerror(e));
    }
    int failed = 0;
    for (int i = 0; i < PROGRAMS; i++) { int status; waitpid(pids[i], &status, 0); failed += status != 0; }
    take(fd, ways[w], 1); take(fd, ways[w], 0);
    struct shared f;
    ssize_t got = pread(fd, &f, sizeof f, 0);
    printf("%s: failed %d, count %u, each %u %u %u, torn or old %u\n", ways[w], failed, s->count, s->seen[0], s->seen[1], s->seen[2], s->wrong);
    printf("%s: the file says %u, %d\n", ways[w], f.count, got == sizeof f && !memcmp(&f, s, sizeof f));
    munmap(s, SIZE); close(fd); unlink("shared");
  }
  return 0;
}
