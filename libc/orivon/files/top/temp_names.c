// tmpnam and tempnam: a name that nothing has at the moment it is made. musl's own ask a stat call the host does not take.
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/stat.h>

#define TRIES 100

static int free_name(char *end) {
  unsigned char random[6];
  if (getentropy(random, sizeof random) != 0) return 0;
  for (int i = 0; i < 6; i++) end[i] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-"[random[i] & 63];
  return 1;
}

static int taken(const char *path) {
  struct stat status;
  return lstat(path, &status) == 0 || errno != ENOENT;
}

char *tmpnam(char *buffer) {
  static char internal[L_tmpnam];
  char name[] = "/tmp/tmpnam_XXXXXX";
  int before = errno;
  for (int tries = 0; tries < TRIES; tries++) {
    if (!free_name(name + sizeof name - 7)) return 0;
    if (!taken(name)) { errno = before; return strcpy(buffer ? buffer : internal, name); }
  }
  return 0;
}

char *tempnam(const char *dir, const char *prefix) {
  if (!dir) dir = "/tmp";
  if (!prefix) prefix = "temp";
  size_t dirlen = strlen(dir), prefixlen = strlen(prefix);
  size_t length = dirlen + 1 + prefixlen + 1 + 6 + 1;
  if (length > 4096) { errno = ENAMETOOLONG; return 0; }
  char *name = malloc(length);
  if (!name) return 0;
  snprintf(name, length, "%s/%s_XXXXXX", dir, prefix);
  int before = errno;
  for (int tries = 0; tries < TRIES; tries++) {
    if (!free_name(name + length - 7)) break;
    if (!taken(name)) { errno = before; return name; }
  }
  free(name);
  return 0;
}
