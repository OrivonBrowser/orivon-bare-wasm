// ftw over nftw, so that the callback gets the types ftw names and not nftw's.
#define _GNU_SOURCE
#include "orivon_any.h"
#include <ftw.h>
#include <sys/stat.h>

static _Thread_local int (*current)(const char *, const struct stat *, int);

static int call(const char *path, const struct stat *status, int type, struct FTW *info) {
  (void)info;
  int kind = type == FTW_SLN ? FTW_NS : type == FTW_DP ? FTW_D : type;
  return ORIVON_CALL("ippi", current, ((long long[]){ORIVON_WORD(path), ORIVON_WORD(status), kind}), path, status, kind);
}

int ftw(const char *path, int (*visit)(const char *, const struct stat *, int), int fd_limit) {
  int (*before)(const char *, const struct stat *, int) = current;
  current = visit;
  int result = nftw(path, call, fd_limit, FTW_PHYS);
  current = before;
  return result;
}
