// build: eh
// The mode of what mknod, mkfifo and O_TMPFILE make, and what stat says of a pipe and of a FIFO.
// covers: f:chmod f:fstat f:linkat f:lseek f:mkfifo f:mknod f:pipe f:stat
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static void show (const char *name, int rc, const struct stat *st) {
  if (rc != 0) { printf("%s: errno %d\n", name, errno); return; }
  printf("%s: %s %o mine %d\n", name, S_ISFIFO(st->st_mode) ? "fifo" : S_ISREG(st->st_mode) ? "file" : "other",
    (unsigned) st->st_mode & 07777, st->st_uid == getuid());
}

int main (void) {
  struct stat st;
  int ends[2];
  umask(022);
  unlink("made-fifo"); unlink("made-node"); unlink("made-named");
  show("mkfifo 0600", mkfifo("made-fifo", 0600) || stat("made-fifo", &st), &st);
  show("chmod fifo 0640", chmod("made-fifo", 0640) || stat("made-fifo", &st), &st);
  show("mknod 0640", mknod("made-node", S_IFREG | 0640, 0) || stat("made-node", &st), &st);
  int fd = open(".", O_TMPFILE | O_RDWR, 0600);
  show("tmpfile 0600", fd < 0 || fstat(fd, &st), &st);
  if (fd >= 0) {
    char path[64];
    snprintf(path, sizeof path, "/proc/self/fd/%d", fd);
    show("tmpfile named", linkat(AT_FDCWD, path, AT_FDCWD, "made-named", AT_SYMLINK_FOLLOW) || stat("made-named", &st), &st);
  }
  show("pipe", pipe(ends) || fstat(ends[0], &st), &st);
  printf("pipe seek refused: %d\n", lseek(ends[0], 0, SEEK_CUR) < 0 && errno == ESPIPE);
  unlink("made-fifo"); unlink("made-node"); unlink("made-named");
  return 0;
}
