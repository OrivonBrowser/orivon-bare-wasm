// Walking and matching names: nftw, ftw, glob, fnmatch, realpath, dirname.
// covers: f:nftw f:ftw f:glob f:globfree f:fnmatch f:realpath f:dirname
#include "t.h"
#include <ftw.h>
#include <glob.h>
#include <fnmatch.h>
#include <libgen.h>
#include <limits.h>

static char *found[64];
static int nfound;
static int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static const char *typ(int t) {
  return t == FTW_F ? "F" : t == FTW_D ? "D" : t == FTW_DNR ? "DNR" : t == FTW_NS ? "NS" : t == FTW_SL ? "SL" : t == FTW_DP ? "DP" : t == FTW_SLN ? "SLN" : "?";
}
static int see(const char *p, const struct stat *s, int t, struct FTW *f) {
  char b[300];
  snprintf(b, sizeof b, "%s %s L%d base=%s %s", p, typ(t), f->level, p + f->base, S_ISREG(s->st_mode) && t == FTW_F ? (s->st_size ? "data" : "empty") : "");
  found[nfound++] = strdup(b);
  return 0;
}
static int seeold(const char *p, const struct stat *s, int t) {
  char b[300];
  snprintf(b, sizeof b, "%s %s", p, typ(t));
  found[nfound++] = strdup(b);
  return 0;
}
static int stop(const char *p, const struct stat *s, int t, struct FTW *f) { return f->level ? 7 : 0; }
static void dump(const char *what, int r) {
  printf("%s -> %d, %d\n", what, r, nfound);
  qsort(found, nfound, sizeof *found, cmp);
  for (int i = 0; i < nfound; i++) { printf("  %s\n", found[i]); free(found[i]); }
  nfound = 0;
}
static void gl(const char *pat, int flags) {
  glob_t g = {0};
  if (flags & GLOB_DOOFFS) g.gl_offs = 2;
  int r = glob(pat, flags, NULL, &g);
  printf("glob %s %#x -> %s %zu:", pat, flags & ~GLOB_DOOFFS, r == 0 ? "0" : r == GLOB_NOMATCH ? "NOMATCH" : r == GLOB_ABORTED ? "ABORTED" : "?", r ? 0 : (size_t)g.gl_pathc);
  if (!r) for (size_t i = 0; i < g.gl_pathc; i++) printf(" %s", g.gl_pathv[(flags & GLOB_DOOFFS ? 2 : 0) + i]);
  if (!r && (flags & GLOB_DOOFFS)) printf(" (nulls %d)", !g.gl_pathv[0] && !g.gl_pathv[1]);
  putchar('\n');
  globfree(&g);
}

int main(void) {
  // Below the root: "." and relative answers mean what they do anywhere.
  mkdir("top", 0755);
  chdir("top");
  char b[PATH_MAX];
  mkdir("t", 0755);
  mkdir("t/a", 0755);
  mkdir("t/a/b", 0755);
  put("t/f", "x");
  put("t/a/g", "");
  put("t/a/b/h.c", "x");
  put("t/a/b/i.h", "x");
  put("t/.dot", "x");
  symlink("f", "t/lf");
  symlink("a", "t/la");
  symlink("none", "t/ld");
    dump("nftw phys", nftw("t", see, 8, FTW_PHYS));
  dump("nftw depth one fd", nftw("t", see, 1, FTW_DEPTH | FTW_PHYS));
  dump("nftw chdir", nftw("t/a", see, 4, FTW_CHDIR | FTW_PHYS));
  getcwd(b, sizeof b);
  dump("nftw mount", nftw("t/a", see, 4, FTW_MOUNT));
  errno = 0;
  CK("nftw missing", nftw("none", see, 4, 0));
  dump("nftw file", nftw("t/f", see, 4, 0));
  CK("nftw stop", nftw("t", stop, 4, FTW_PHYS));
  dump("ftw of a tree without links", ftw("t/a", seeold, 4));
  CK("ftw missing", ftw("none", seeold, 4));
  chdir("t");
  gl("*", 0);
  gl("*", GLOB_PERIOD);
  gl(".*", 0);
  gl("a/*", 0);
  gl("a/*/*.[ch]", 0);
  gl("*/b", 0);
  gl("a*", GLOB_MARK);
  gl("l*", GLOB_MARK);
  gl("?", 0);
  gl("[!a]*", 0);
  gl("~nobody-there", 0);
  gl("zz*", 0);
  gl("zz*", GLOB_NOCHECK);
  gl("f", 0);
  gl("ld", 0);
  gl("a/", 0);
  gl("*/", 0);
  gl("\\*", 0);
  gl("\\*", GLOB_NOESCAPE);
  gl("*", GLOB_DOOFFS);
  gl("f/*", GLOB_ERR);
  put("u", "u"); put("v", "v");
  glob_t g = {0};
  glob("u", 0, NULL, &g);
  glob("v", GLOB_APPEND, NULL, &g);
  printf("append %zu %s %s\n", g.gl_pathc, g.gl_pathv[0], g.gl_pathv[1]);
  globfree(&g);
  chdir("..");
  const char *fn[][2] = {{"*", "a/b"}, {"*", ".x"}, {"a*b", "ab"}, {"a?b", "axb"}, {"a?b", "a/b"}, {"[a-c]", "b"}, {"[!a-c]", "b"}, {"[^a-c]", "d"},
    {"[[:digit:]]*", "1x"}, {"a\\*", "a*"}, {"a\\*", "ab"}, {"*.c", "x.c"}, {"*/*", "a/b"}, {"[", "["}, {"a[", "a["}, {"", ""}, {"?", ""}, {"ABC", "abc"}, {"a/*", "a/.x"}};
  int flags[] = {0, FNM_PATHNAME, FNM_PERIOD, FNM_NOESCAPE, FNM_CASEFOLD, FNM_PATHNAME | FNM_PERIOD, FNM_LEADING_DIR};
  for (unsigned i = 0; i < sizeof fn / sizeof *fn; i++) {
    printf("fnmatch %-10s %-5s", fn[i][0], fn[i][1]);
    for (unsigned j = 0; j < sizeof flags / sizeof *flags; j++) putchar(fnmatch(fn[i][0], fn[i][1], flags[j]) ? '0' : '1');
    putchar('\n');
  }
  // realpath: every link followed, every part checked.
  char cwd[PATH_MAX];
  getcwd(cwd, sizeof cwd);
  size_t n = strlen(cwd);
  const char *paths[] = {".", "t", "t/", "t/./a/../f", "t/lf", "t/la/b/../g", "t/la/..", "t/ld", "t/none", "none/x", "t/f/", "t/f/..", "/..", ""};
  for (unsigned i = 0; i < sizeof paths / sizeof *paths; i++) {
    errno = 0;
    char *r = realpath(paths[i], NULL);
    printf("realpath '%s' = %s\n", paths[i], !r ? en(errno) : !strncmp(r, cwd, n) ? r + n : r);
    free(r);
  }
  CK("realpath NULL", realpath(NULL, b) ? 0 : -1);
  const char *dn[] = {"/usr/lib", "/usr/", "usr", "/", ".", "..", "a/b//", "", "a//b"};
  for (unsigned i = 0; i < sizeof dn / sizeof *dn; i++) {
    char c[64];
    strcpy(c, dn[i]);
    printf("dirname '%s' = %s\n", dn[i], dirname(c));
  }
  printf("dirname NULL = %s\n", dirname(NULL));
  return 0;
}
