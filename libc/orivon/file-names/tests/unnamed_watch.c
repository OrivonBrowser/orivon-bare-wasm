// A file with no name: a listing and a look at its folder do not show it, what a watch of the folder hears of it, and the folder can go.
// build: eh
// covers: o:O_TMPFILE f:inotify_add_watch f:linkat
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <unistd.h>
#include "say.h"
static int in;
static void heard(const char *what) {
  struct pollfd p = {in, POLLIN, 0}; char b[4096] __attribute__((aligned(8)));
  printf("%s:", what);
  while (poll(&p, 1, 300) > 0) {
    ssize_t n = read(in, b, sizeof b);
    // Only what is about a name that a listing shows: a kernel may call the nameless one by its number.
    for (char *q = b; q < b + n; q += sizeof(struct inotify_event) + ((struct inotify_event *)q)->len) {
      struct inotify_event *e = (void *)q;
      if (e->len && e->name[0] == '#') continue;
      printf(" %x %s", e->mask, e->len ? e->name : ".");
    }
  }
  printf("\n");
}
static int names(const char *at) { DIR *d = opendir(at); int n = 0; for (struct dirent *e; (e = readdir(d));) if (e->d_name[0] != '.' || (e->d_name[1] && e->d_name[1] != '.')) n++; closedir(d); return n; }
int main(void) {
  mkdir("w", 0755);
  in = inotify_init1(0); inotify_add_watch(in, "w", IN_CREATE | IN_DELETE | IN_MOVE | IN_MODIFY | IN_CLOSE_WRITE | IN_ATTRIB);
  int fd = open("w", O_TMPFILE | O_RDWR, 0600);
  write(fd, "abc", 3);
  heard("made and written");
  printf("listed: %d\n", names("w"));
  struct stat s; fstat(fd, &s); printf("links %d size %d\n", (int)s.st_nlink, (int)s.st_size);
  char me[64]; snprintf(me, sizeof me, "/proc/self/fd/%d", fd);
  printf("linkat: %d\n", linkat(AT_FDCWD, me, AT_FDCWD, "w/named", AT_SYMLINK_FOLLOW));
  heard("named");
  printf("listed: %d\n", names("w"));
  close(fd);
  int other = open("w", O_TMPFILE | O_WRONLY, 0600);
  unlink("w/named");
  heard("removed");
  printf("rmdir with one open: %d\n", rmdir("w"));
  printf("write after: %d\n", (int)write(other, "x", 1));
  close(other);
  return 0;
}
