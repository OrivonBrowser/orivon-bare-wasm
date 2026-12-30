// covers: f:link f:unlink e:ENOSPC
// linux: no, needs a volume of 48 MB
// Links on a disk with no room left: each is refused with ENOSPC or is whole, no file loses its bytes with its first name, names still go, and with room links are made again.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { FILES = 60 };
static char chunk[1 << 16];
/** Whether the file `name` holds what file `n` was given: 1, 0 for other bytes, -1 where there is none. */
static int holds(const char *name, int n) {
  char want[64], got[64]; int fd = open(name, O_RDONLY); if (fd < 0) return -1;
  int len = snprintf(want, sizeof want, "bytes of file %d", n); ssize_t r = read(fd, got, sizeof got); close(fd);
  return r == len && !memcmp(want, got, len);
}
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); mkdir("fl", 0755); chdir("fl");
  char a[32], b[32], text[64]; struct stat st;
  for (int i = 0; i < FILES; i++) { snprintf(a, sizeof a, "a%d", i); int fd = open(a, O_CREAT | O_EXCL | O_WRONLY, 0444); int len = snprintf(text, sizeof text, "bytes of file %d", i); write(fd, text, len); close(fd); }
  printf("a link that stays: %d", link("a0", "kept")); stat("kept", &st); printf(", names %d\n", (int)st.st_nlink);
  int fd = open("fill", O_CREAT | O_WRONLY, 0644), size = sizeof chunk; memset(chunk, 'f', sizeof chunk);
  /* No more than a small volume holds: on a large one this fails instead of filling it. */
  for (long long done = 0; size > 0 && done < 200 << 20;) { errno = 0; ssize_t r = write(fd, chunk, size); if (r == size) done += r; else size /= 2; }
  if (size > 0) { unlink("fill"); puts("this volume is too large for the test"); return 1; }
  printf("the disk is full: %s\n", errno == ENOSPC ? "ENOSPC" : strerror(errno));
  int made = 0, refused = 0, other = 0, lost = 0, stuck = 0, stray = 0;
  for (int i = 1; i < FILES; i++) {
    snprintf(a, sizeof a, "a%d", i); snprintf(b, sizeof b, "b%d", i); errno = 0;
    if (link(a, b) == 0) {
      made++;
      /* every third keeps both names, and is asked about */
      if (i % 3 == 0) { if (holds(a, i) != 1 || holds(b, i) != 1) lost++; }
      else { if (unlink(a)) stuck++; if (holds(b, i) != 1) lost++; }
    } else { if (errno == ENOSPC) refused++; else { other++; printf("link %d: %s\n", i, strerror(errno)); } if (holds(a, i) != 1) lost++; if (holds(b, i) != -1) stray++; }
  }
  printf("all accounted for: %d, with another errno: %d, files that lost their bytes: %d, names that would not go: %d, names of refused links: %d\n", made + refused + other == FILES - 1, other, lost, stuck, stray);
  close(fd); printf("fill goes: %d\n", unlink("fill"));
  int whole = 0, again = 0;
  for (int i = 1; i < FILES; i++) { snprintf(a, sizeof a, "a%d", i); snprintf(b, sizeof b, "b%d", i); if (holds(a, i) == 1 || holds(b, i) == 1) whole++;
    if (holds(b, i) == -1 && link(a, b) == 0 && unlink(a) == 0) again++; else if (holds(b, i) == 1) again++; }
  printf("whole with room again: %d, linked in the end: %d\n", whole, again);
  int last = 0; for (int i = 1; i < FILES; i++) { snprintf(b, sizeof b, "b%d", i); last += holds(b, i) == 1; }
  printf("whole at the end: %d, kept %d and %d\n", last, holds("a0", 0), holds("kept", 0));
  return 0;
}
