// Temporary files and folders: the mkstemp family, mkdtemp, mktemp, tmpfile, tempnam, tmpnam.
// covers: f:mkstemp f:mkostemp f:mkstemps f:mkostemps f:mkdtemp f:mktemp f:tmpfile f:tempnam f:tmpnam
#include "t.h"
#include <stdio.h>
#include <dirent.h>

static int made(const char *t, const char *pattern, int suffix) {
  size_t n = strlen(pattern);
  if (strlen(t) != n) return 0;
  return !strncmp(t, pattern, n - 6 - suffix) && !strcmp(t + n - suffix, pattern + n - suffix) && memcmp(t + n - suffix - 6, "XXXXXX", 6) != 0;
}

int main(void) {
  char a[64], b[64];
  struct stat s;
  strcpy(a, "tXXXXXX");
  int fd;
  unsetenv("TMPDIR");
  CKFD("mkstemp", fd, mkstemp(a));
  printf("  named %d\n", made(a, "tXXXXXX", 0));
  CK("write", write(fd, "x", 1));
  CK("read back", pread(fd, b, 1, 0));
  CK("acc", fcntl(fd, F_GETFL) & O_ACCMODE);
  CK("cloexec", fcntl(fd, F_GETFD));
  CK("stat", stat(a, &s));
  close(fd);
  strcpy(b, "tXXXXXX");
  fd = mkstemp(b);
  printf("  different names %d\n", strcmp(a, b) != 0);
  close(fd); unlink(a); unlink(b);
  strcpy(a, "tXXXXX");
  CK("too few X", mkstemp(a)); printf("  left %s\n", a);
  strcpy(a, "tXXXXXXy");
  CK("X not at the end", mkstemp(a));
  strcpy(a, "none/tXXXXXX");
  CK("missing folder", mkstemp(a));
  strcpy(a, "");
  CK("empty", mkstemp(a));
  strcpy(a, "tXXXXXX");
  CKFD("mkostemp cloexec append", fd, mkostemp(a, O_CLOEXEC | O_APPEND));
  CK("  cloexec", fcntl(fd, F_GETFD));
  CK("  append", (fcntl(fd, F_GETFL) & O_APPEND) != 0);
  CK("  acc", fcntl(fd, F_GETFL) & O_ACCMODE);
  close(fd); unlink(a);
  strcpy(a, "preXXXXXX.txt");
  CKFD("mkstemps", fd, mkstemps(a, 4));
  printf("  named %d\n", made(a, "preXXXXXX.txt", 4));
  close(fd); unlink(a);
  strcpy(a, "preXXXXXX.txt");
  CK("suffix too long", mkstemps(a, 20));
  CK("suffix negative", mkstemps(a, -1));
  CK("suffix wrong", mkstemps(a, 1));
  strcpy(a, "preXXXXXX.c");
  CKFD("mkostemps", fd, mkostemps(a, 2, O_CLOEXEC));
  printf("  named %d cloexec %d\n", made(a, "preXXXXXX.c", 2), fcntl(fd, F_GETFD));
  close(fd); unlink(a);
  strcpy(a, "dXXXXXX");
  char *r = mkdtemp(a);
  printf("mkdtemp %d named %d\n", r == a, made(a, "dXXXXXX", 0));
  CK("is a folder", stat(a, &s) ? -1 : S_ISDIR(s.st_mode));
  CK("rmdir", rmdir(a));
  strcpy(a, "dX");
  CKP("mkdtemp bad", r, mkdtemp(a));
  strcpy(a, "none/dXXXXXX");
  CKP("mkdtemp missing", r, mkdtemp(a));
  strcpy(a, "mXXXXXX");
  r = mktemp(a);
  printf("mktemp %d named %d made nothing %d\n", r == a, made(a, "mXXXXXX", 0), stat(a, &s) != 0);
  strcpy(a, "mX");
  r = mktemp(a);
  printf("mktemp bad: same pointer %d empty %d errno %s\n", r == a, !*a, en(errno));
  FILE *f = tmpfile();
  printf("tmpfile %d\n", f != NULL);
  if (f) {
    CK("fprintf", fprintf(f, "hello"));
    rewind(f);
    printf("  got %d\n", fgets(b, sizeof b, f) && !strcmp(b, "hello"));
    fstat(fileno(f), &s);
    printf("  links %d\n", (int)s.st_nlink);
    CK("fclose", fclose(f));
  }
  DIR *tmp = opendir("/tmp");
  struct dirent *entry;
  int left = 0;
  while (tmp && (entry = readdir(tmp))) left += !strncmp(entry->d_name, "tmpfile_", 8);
  if (tmp) closedir(tmp);
  printf("tmpfile leaves %d\n", left);
  char *t = tempnam(".", "pf");
  printf("tempnam %d starts %d absent %d\n", t != NULL, t && !strncmp(t, "./pf", 4), t && stat(t, &s) != 0);
  free(t);
  t = tempnam(NULL, NULL);
  printf("tempnam NULL %d under /tmp %d\n", t != NULL, t && !strncmp(t, "/tmp/", 5));
  free(t);
  char n1[L_tmpnam], n2[L_tmpnam];
  printf("tmpnam %d %d\n", tmpnam(n1) == n1, tmpnam(n2) == n2);
  printf("  different %d under /tmp %d absent %d\n", strcmp(n1, n2) != 0, !strncmp(n1, "/tmp/", 5), stat(n1, &s) != 0);
  char *m = tmpnam(NULL);
  printf("tmpnam NULL %d\n", m && !strncmp(m, "/tmp/", 5));
  return 0;
}
