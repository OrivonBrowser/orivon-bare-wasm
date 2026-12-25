// The calls no other test makes by their own names.
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/xattr.h>
#include <time.h>
#include <unistd.h>
#include "say.h"

// glibc has these only as system calls, and gets only as an old symbol.
char *gets(char *);
#ifdef __orivon__
#include <stropts.h>
// No header of this library declares these, as none of glibc's does.
int capget(void *, void *);
int capset(void *, void *);
int init_module(void *, unsigned long, const char *);
int delete_module(const char *, unsigned int);
int pivot_root(const char *, const char *);
int stime(const time_t *);
int issetugid(void);
#else
static int isastream(int fd) { return fcntl(fd, F_GETFD) < 0 ? -1 : 0; }
static int issetugid(void) { return 0; }
#define capget(h, d) syscall(SYS_capget, h, d)
#define capset(h, d) syscall(SYS_capset, h, d)
#define init_module(a, b, c) syscall(SYS_init_module, a, b, c)
#define delete_module(a, b) syscall(SYS_delete_module, a, b)
#define pivot_root(a, b) syscall(SYS_pivot_root, a, b)
#define stime(t) syscall(SYS_clock_settime, CLOCK_REALTIME, &(struct timespec){ *(t), 0 })
#endif

int main(void) {
  char file[] = "/tmp/table-more-XXXXXX";
  int fd = mkstemp(file);
  SAY("lremovexattr of a name not there", lremovexattr(file, "user.none"));
  char handle[sizeof(struct file_handle) + 128];
  struct file_handle *h = (struct file_handle *)handle;
  h->handle_bytes = 128;
  int mount;
  int r = name_to_handle_at(AT_FDCWD, file, h, &mount, 0);
  // A file system may give handles or say it has none.
  printf("name_to_handle_at %s\n", r == 0 || errno == EOPNOTSUPP ? "answers" : why(errno));
  SAY("isastream", isastream(fd) == 0 ? 0 : -1);
  SAY("issetugid", issetugid() == 0 ? 0 : -1);
  unsigned int header[2] = { 0x20080522, 0 }, data[6];
  SAY("capget", capget((void *)header, (void *)data));
  printf("capabilities %u %u\n", data[0], data[1]);
  data[0] = data[1] = 1;
  SAY("capset of a capability", capset((void *)header, (void *)data));
  SAY("init_module", init_module((void *)"", 0, ""));
  SAY("delete_module", delete_module("no_such_module", 0));
  printf("pivot_root fails %d\n", pivot_root("/nowhere", "/nowhere") < 0);
  time_t now = time(0);
  SAY("stime", stime(&now));
  FILE *in = freopen(file, "w+", stdin);
  fputs("a line\n", in);
  rewind(in);
  char line[64];
  printf("gets %s\n", gets(line) ? line : "nothing");
  unlink(file);
  return 0;
}
