// RLIMIT_FSIZE stops every way of making a file longer: a write, the copying calls and fallocate.
// covers: f:copy_file_range f:fallocate f:lseek f:sendfile f:setrlimit f:splice
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/sendfile.h>
#include <unistd.h>

static void say(const char *what, long got) {
  printf("%s: %ld %s\n", what, got, got < 0 ? strerror(errno) : "ok");
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  signal(SIGXFSZ, SIG_IGN);
  int from = open("fsize-from.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  static char data[8192];
  write(from, data, sizeof data);
  // Above anything this program prints, since its output is a file too.
  struct rlimit most = {4096, 4096};
  say("limit", setrlimit(RLIMIT_FSIZE, &most));
  int to = open("fsize-to.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);

  off_t in = 0, out = 0;
  say("copy_file_range", copy_file_range(from, &in, to, &out, 8192, 0));
  say("copy_file_range past", copy_file_range(from, &in, to, &out, 100, 0));

  ftruncate(to, 0);
  lseek(to, 0, SEEK_SET);
  in = 0;
  say("sendfile", sendfile(to, from, &in, 8192));
  say("sendfile past", sendfile(to, from, &in, 100));

  int ends[2];
  pipe(ends);
  write(ends[1], data, 100);
  ftruncate(to, 0);
  out = 4046;
  say("splice", splice(ends[0], 0, to, &out, 100, 0));
  say("splice past", splice(ends[0], 0, to, &out, 10, 0));

  ftruncate(to, 0);
  say("fallocate", fallocate(to, 0, 0, 4096));
  say("fallocate past", fallocate(to, 0, 0, 4097));
  say("fallocate keeping the size", fallocate(to, FALLOC_FL_KEEP_SIZE, 0, 100));
  say("size", lseek(to, 0, SEEK_END));
  unlink("fsize-from.tmp");
  unlink("fsize-to.tmp");
  return 0;
}
