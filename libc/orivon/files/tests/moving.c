// Memory files with their seals, and the calls that move bytes between descriptors without the program's buffers.
// build: eh
// covers: f:copy_file_range f:fcntl f:lseek f:memfd_create f:pwrite f:sendfile f:splice f:tee f:vmsplice f:write
#define _GNU_SOURCE
#include "errname.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/sendfile.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <unistd.h>

static const char *err(long result) { return result < 0 ? errname(errno) : "ok"; }

static void show(const char *label, int fd) {
  char buf[128];
  ssize_t n = pread(fd, buf, sizeof buf, 0);
  printf("%s %zd %.*s\n", label, n, (int)(n < 0 ? 0 : n), buf);
}

int main(void) {
  chdir("/tmp");
  int mem = memfd_create("name", MFD_ALLOW_SEALING | MFD_CLOEXEC);
  printf("memfd %s\n", err(mem));
  printf("write %zd\n", write(mem, "abcdefgh", 8));
  struct stat st;
  fstat(mem, &st);
  printf("regular %d size %ld links %d\n", S_ISREG(st.st_mode) != 0, (long)st.st_size, (int)st.st_nlink);
  void *map = mmap(0, 8, PROT_READ, MAP_SHARED, mem, 0);
  printf("mapped %.8s\n", (char *)map);
  munmap(map, 8);
  char path[32];
  snprintf(path, sizeof path, "/proc/self/fd/%d", mem);
  int again = open(path, O_RDONLY);
  printf("reopen %s\n", err(again));
  show("through proc", again);
  printf("seals %d\n", fcntl(mem, F_GET_SEALS));
  printf("seal grow %s\n", err(fcntl(mem, F_ADD_SEALS, F_SEAL_GROW | F_SEAL_SHRINK)));
  printf("grow %s\n", err(pwrite(mem, "x", 1, 20)));
  printf("inside %s\n", err(pwrite(mem, "X", 1, 0)));
  printf("truncate %s %s\n", err(ftruncate(mem, 2)), err(ftruncate(mem, 100)));
  printf("seal write %s\n", err(fcntl(mem, F_ADD_SEALS, F_SEAL_WRITE | F_SEAL_SEAL)));
  printf("write now %s\n", err(pwrite(mem, "Y", 1, 0)));
  printf("seal more %s\n", err(fcntl(mem, F_ADD_SEALS, F_SEAL_FUTURE_WRITE)));
  printf("seals %d\n", fcntl(mem, F_GET_SEALS));
  int plain = memfd_create("plain", 0);
  printf("plain seals %d add %s\n", fcntl(plain, F_GET_SEALS), err(fcntl(plain, F_ADD_SEALS, F_SEAL_WRITE)));
  printf("bad flags %s\n", err(memfd_create("x", 0x1000)));
  int file = open("moving", O_CREAT | O_TRUNC | O_RDWR, 0644);
  printf("file seals %s\n", err(fcntl(file, F_GET_SEALS)));

  write(file, "0123456789", 10);
  int copy = open("moving.copy", O_CREAT | O_TRUNC | O_RDWR, 0644);
  off_t from = 2, to = 0;
  printf("copy_file_range %zd", copy_file_range(file, &from, copy, &to, 5, 0));
  printf(" offsets %ld %ld position %ld\n", (long)from, (long)to, (long)lseek(file, 0, SEEK_CUR));
  show("copy", copy);
  lseek(file, 8, SEEK_SET);
  ssize_t first = copy_file_range(file, 0, copy, 0, 100, 0);
  ssize_t then = copy_file_range(file, 0, copy, 0, 100, 0);
  printf("copy from position %zd then %zd\n", first, then);
  printf("copy flags %s\n", err(copy_file_range(file, 0, copy, 0, 1, 1)));
  off_t at = 0;
  lseek(copy, 0, SEEK_END);
  printf("sendfile %zd offset", sendfile(copy, file, &at, 4));
  printf(" %ld\n", (long)at);
  show("copy", copy);

  int in[2], out[2];
  pipe(in);
  pipe(out);
  at = 1;
  printf("splice file to pipe %zd\n", splice(file, &at, in[1], 0, 6, 0));
  printf("tee %zd\n", tee(in[0], out[1], 100, 0));
  char buf[64];
  ssize_t n = read(out[0], buf, sizeof buf);
  printf("tee copy %zd %.*s\n", n, (int)n, buf);
  int dest = open("moving.spliced", O_CREAT | O_TRUNC | O_RDWR, 0644);
  printf("splice pipe to file %zd\n", splice(in[0], 0, dest, 0, 100, 0));
  show("spliced", dest);
  printf("splice empty %s\n", err(splice(in[0], 0, dest, 0, 1, SPLICE_F_NONBLOCK)));
  printf("splice no pipe %s\n", err(splice(file, 0, dest, 0, 1, 0)));
  off_t zero = 0;
  printf("pipe offset %s\n", err(splice(in[0], &zero, dest, 0, 1, 0)));
  struct iovec parts[2] = {{"vm", 2}, {"splice", 6}};
  printf("vmsplice %zd\n", vmsplice(in[1], parts, 2, 0));
  n = read(in[0], buf, sizeof buf);
  printf("read %zd %.*s\n", n, (int)n, buf);
  printf("vmsplice to file %s\n", err(vmsplice(file, parts, 2, 0)));
  close(in[1]);
  printf("splice at end %zd\n", splice(in[0], 0, dest, 0, 10, 0));
  unlink("moving"); unlink("moving.copy"); unlink("moving.spliced");
  return 0;
}
