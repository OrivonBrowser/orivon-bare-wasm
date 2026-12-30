// A rollback-journal database's calls: byte-range locks at the file's lock page, a journal made with O_EXCL, synced, and removed, pages
// written in place, and another process that finds the database busy and then reads it whole.
// build: fork
// covers: f:fcntl f:fsync f:fdatasync f:pread f:pwrite f:ftruncate f:unlink f:open f:stat o:O_EXCL o:O_CREAT
#include "t.h"
#include <sys/wait.h>

#define PENDING 0x40000000L
#define RESERVED (PENDING + 1)
#define SHARED (PENDING + 2)
#define SHARED_SIZE 510
#define PAGE 4096

static int lock(int fd, int type, long start, long len) {
  struct flock l = {0};
  l.l_type = type; l.l_whence = SEEK_SET; l.l_start = start; l.l_len = len;
  return fcntl(fd, F_SETLK, &l);
}
static int page_is(int fd, int n, char c) {
  char b[PAGE];
  if (pread(fd, b, PAGE, (long)n * PAGE) != PAGE) return 0;
  return b[0] == c && b[PAGE - 1] == c;
}
static int tell[2], go[2];
static void reader(void) {
  char c;
  int fd = open("db", O_RDWR);
  read(go[0], &c, 1);
  // The writer holds PENDING: a new reader is turned away.
  CK("reader pending lock", lock(fd, F_RDLCK, PENDING, 1));
  write(tell[1], "a", 1);
  read(go[0], &c, 1);
  CK("reader after commit: pending", lock(fd, F_RDLCK, PENDING, 1));
  CK("reader shared", lock(fd, F_RDLCK, SHARED, SHARED_SIZE));
  lock(fd, F_UNLCK, PENDING, 1);
  printf("reader sees pages %d %d %d\n", page_is(fd, 0, 'n'), page_is(fd, 1, 'n'), page_is(fd, 2, 'n'));
  struct stat s;
  CK("journal gone", stat("db-journal", &s));
}

int main(void) {
  pipe(tell); pipe(go);
  int db = open("db", O_RDWR | O_CREAT, 0644);
  char page[PAGE];
  memset(page, 'o', PAGE);
  for (int i = 0; i < 3; i++) pwrite(db, page, PAGE, (long)i * PAGE);
  CK("sync", fsync(db));
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) { reader(); fflush(stdout); _exit(0); }
  CK("shared", lock(db, F_RDLCK, SHARED, SHARED_SIZE));
  CK("reserved", lock(db, F_WRLCK, RESERVED, 1));
  int j = open("db-journal", O_RDWR | O_CREAT | O_EXCL, 0644);
  CK("journal", j < 0 ? -1 : 0);
  CK("journal again", open("db-journal", O_RDWR | O_CREAT | O_EXCL, 0644));
  for (int i = 0; i < 3; i++) { pread(db, page, PAGE, (long)i * PAGE); pwrite(j, page, PAGE, (long)i * PAGE); }
  CK("journal sync", fdatasync(j));
  int dir = open(".", O_RDONLY);
  CK("folder sync", fsync(dir));
  CK("pending", lock(db, F_WRLCK, PENDING, 1));
  write(go[1], "a", 1);
  char c;
  read(tell[0], &c, 1);
  CK("exclusive", lock(db, F_WRLCK, SHARED, SHARED_SIZE));
  memset(page, 'n', PAGE);
  for (int i = 0; i < 3; i++) pwrite(db, page, PAGE, (long)i * PAGE);
  CK("grow then cut", ftruncate(db, 3 * PAGE));
  CK("db sync", fsync(db));
  close(j);
  CK("commit: unlink journal", unlink("db-journal"));
  CK("folder sync", fsync(dir));
  CK("release", lock(db, F_UNLCK, PENDING, 2 + SHARED_SIZE));
  write(go[1], "b", 1);
  waitpid(pid, 0, 0);
  return 0;
}
