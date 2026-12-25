#define _GNU_SOURCE
#include "errname.h"
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// The result of a call as a program reads it.
static const char *err(long result) { return result < 0 ? errname(errno) : "ok"; }

static void mode_of(const char *label, const char *path) {
  struct stat st;
  if (stat(path, &st)) printf("%s: %s\n", label, errname(errno));
  else printf("%s: %o\n", label, (unsigned)st.st_mode & 07777);
}

// A folder of the test's own, so that nothing is left of an earlier run.
static void workplace(const char *name) {
  char path[64];
  snprintf(path, sizeof path, "%s", name);
  mkdir(path, 0755);
  if (chdir(path)) { printf("no workplace\n"); exit(1); }
}
