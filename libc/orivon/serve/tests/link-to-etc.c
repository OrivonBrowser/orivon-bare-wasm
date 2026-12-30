// A server follows a link in its folder to a file of /etc, as nginx does with a certificate or a resolver's file.
// covers: f:open f:stat
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main (void) {
  static const char *targets[] = { "/etc/resolv.conf", "/etc/hosts", "/etc/protocols", "/etc/host.conf", "/etc/passwd", "/dev/null" };
  for (unsigned i = 0; i < sizeof targets / sizeof *targets; i++) {
    unlink("l");
    if (symlink(targets[i], "l")) { printf("symlink %s: %s\n", targets[i], strerror(errno)); continue; }
    struct stat through, direct;
    int d = stat(targets[i], &direct), t = stat("l", &through);
    int fd = open("l", O_RDONLY);
    int e = errno;
    char buf[64];
    printf("%s: direct %s, stat %s, open %s, read %s, same %s\n", targets[i], d ? "no" : "yes", t ? "no" : "yes",
      fd < 0 ? strerror(e) : "yes", fd < 0 ? "-" : read(fd, buf, sizeof buf) >= 0 ? "yes" : strerror(errno),
      !d && !t && through.st_ino == direct.st_ino && through.st_uid == direct.st_uid ? "yes" : "no");
    if (fd >= 0) close(fd);
  }
  unlink("l");
  return 0;
}
