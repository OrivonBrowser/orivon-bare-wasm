// The fields of stat, fstatat and statx.
// build: eh
// needs: ids
#include "common.h"

int main(void) {
  umask(022);
  workplace("w");
  int fd = open("f", O_CREAT | O_WRONLY | O_TRUNC, 0644);
  char block[5000] = {1};
  write(fd, block, sizeof block);
  struct stat st, again;
  printf("stat %s\n", err(stat("f", &st)));
  printf("mine %d %d\n", st.st_uid == getuid(), st.st_gid == getgid());
  printf("links %d size %ld\n", (int)st.st_nlink, (long)st.st_size);
  printf("blocks cover %d whole %d\n", st.st_blocks * 512 >= st.st_size, st.st_blocks <= 16);
  printf("block size %d\n", st.st_blksize >= 512);
  printf("times %d %d\n", st.st_mtime > 1000000000, st.st_ctime >= st.st_mtime);
  fstat(fd, &again);
  printf("same file %d %d\n", again.st_ino == st.st_ino, again.st_dev == st.st_dev);
  struct stat other;
  stat("/dev/shm", &other);
  printf("another device %d\n", other.st_dev != st.st_dev);
  stat("/dev/null", &other);
  printf("null chr %d rdev %d owner %d\n", S_ISCHR(other.st_mode) != 0, other.st_rdev != 0, (int)other.st_uid);
  usleep(20000);
  chmod("f", 0600);
  stat("f", &again);
  printf("ctime moves %d mtime stays %d\n", again.st_ctim.tv_sec > st.st_ctim.tv_sec || again.st_ctim.tv_nsec > st.st_ctim.tv_nsec,
         again.st_mtim.tv_sec == st.st_mtim.tv_sec && again.st_mtim.tv_nsec == st.st_mtim.tv_nsec);
  printf("fstatat empty %s\n", err(fstatat(fd, "", &again, AT_EMPTY_PATH)));
  printf("empty path %s\n", err(stat("", &again)));
  printf("missing %s under file %s\n", err(stat("none", &again)), err(stat("f/x", &again)));
  printf("slash %s\n", err(stat("f/", &again)));

  struct statx x;
  printf("statx %s\n", err(statx(AT_FDCWD, "f", 0, STATX_ALL, &x)));
  printf("basic %d size %d mode %o regular %d\n", (x.stx_mask & STATX_BASIC_STATS) == STATX_BASIC_STATS, (int)x.stx_size,
         x.stx_mode & 07777, S_ISREG(x.stx_mode) != 0);
  printf("born %d\n", (x.stx_mask & STATX_BTIME) != 0 && x.stx_btime.tv_sec > 1000000000);
  printf("statx fd %s %d\n", err(statx(fd, "", AT_EMPTY_PATH, STATX_SIZE, &x)), (int)x.stx_size);
  printf("statx missing %s\n", err(statx(AT_FDCWD, "none", 0, STATX_ALL, &x)));
  symlink("f", "l");
  statx(AT_FDCWD, "l", AT_SYMLINK_NOFOLLOW, STATX_ALL, &x);
  printf("link %d size %d\n", S_ISLNK(x.stx_mode) != 0, (int)x.stx_size);
  int pipes[2];
  pipe(pipes);
  fstat(pipes[0], &other);
  printf("pipe %d mode %o\n", S_ISFIFO(other.st_mode) != 0, (unsigned)other.st_mode & 07777);
  return 0;
}
