// Reading folders: opendir and its relatives, the positions in a listing, scandir and its orders, and the raw entries.
// covers: f:opendir f:fdopendir f:readdir f:readdir_r f:closedir f:dirfd f:rewinddir f:seekdir f:telldir f:scandir f:alphasort f:versionsort f:getdents f:posix_getdents
#include "t.h"
#include <dirent.h>
#ifdef __GLIBC__ // glibc has no posix_getdents yet; its records are those of getdents64
#define posix_dent dirent64
#define posix_getdents(fd, buf, n, flags) getdents64(fd, (void *)(buf), n)
#endif

static int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static char *all[20000];

static int list(DIR *d, char *out, size_t size) {
  struct dirent *e;
  int n = 0;
  while ((e = readdir(d))) all[n++] = strdup(e->d_name);
  qsort(all, n, sizeof *all, cmp);
  out[0] = 0;
  for (int i = 0; i < n && i < 20; i++) { strncat(out, all[i], size - strlen(out) - 2); strcat(out, " "); }
  for (int i = 0; i < n; i++) free(all[i]);
  return n;
}
static int no_dots(const struct dirent *e) { return e->d_name[0] != '.'; }
static void show(const char *what, int n, struct dirent **l) {
  printf("%s %d:", what, n);
  for (int i = 0; i < n; i++) { printf(" %s", l[i]->d_name); free(l[i]); }
  putchar('\n');
  if (n >= 0) free(l);
}

int main(void) {
  char out[2000];
  DIR *d;
  struct dirent *e;
  mkdir("d", 0755);
  const char *names[] = {"a10", "a9", "a1", "B", "b", ".hidden", "file.010", "file.009", "file.09", "file.9", "a-1", "x"};
  for (unsigned i = 0; i < sizeof names / sizeof *names; i++) { char p[64]; snprintf(p, sizeof p, "d/%s", names[i]); put(p, "1"); }
  mkdir("d/sub", 0755);
  symlink("x", "d/ln");
  CKP("opendir", d, opendir("d"));
  printf("count %d: ", list(d, out, sizeof out)); printf("%s\n", out);
  errno = 0;
  CKP("readdir at end", e, readdir(d));
  rewinddir(d);
  printf("again %d\n", list(d, out, sizeof out));
  // Types and numbers agree with stat.
  rewinddir(d);
  int types = 0, inodes = 0, total = 0;
  while ((e = readdir(d))) {
    char p[300]; struct stat s;
    snprintf(p, sizeof p, "d/%s", e->d_name);
    lstat(p, &s);
    total++;
    types += e->d_type == IFTODT(s.st_mode);
    inodes += !strcmp(e->d_name, "..") || e->d_ino == s.st_ino;
  }
  printf("types right %d inodes right %d\n", types == total, inodes == total);
  // Positions.
  rewinddir(d);
  long at[32]; char seen[32][64]; int n = 0;
  for (;;) {
    long p = telldir(d);
    e = readdir(d);
    if (!e) break;
    at[n] = p; strcpy(seen[n], e->d_name); n++;
  }
  int right = 0;
  for (int i = n - 1; i >= 0; i--) { seekdir(d, at[i]); e = readdir(d); right += e && !strcmp(e->d_name, seen[i]); }
  printf("seekdir back to %d of %d\n", right, n);
  seekdir(d, at[5]); readdir(d);
  e = readdir(d);
  printf("goes on in order %d\n", e && !strcmp(e->d_name, seen[6]));
  int fd = dirfd(d);
  struct stat s;
  CK("dirfd fstat", fstat(fd, &s)); printf("  dir %d\n", S_ISDIR(s.st_mode));
  CK("cloexec", fcntl(fd, F_GETFD));
  int in = openat(fd, "x", O_RDONLY);
  printf("openat by dirfd %d\n", in >= 0);
  close(in);
  CK("closedir", closedir(d));
  CK("its fd is closed", fcntl(fd, F_GETFD));
  CKP("opendir missing", d, opendir("none"));
  CKP("opendir file", d, opendir("d/x"));
  CKP("opendir empty", d, opendir(""));
  CKP("opendir link loop", d, (symlink("loop", "loop"), opendir("loop")));
  fd = open("d", O_RDONLY);
  CKP("fdopendir", d, fdopendir(fd));
  printf("count %d\n", list(d, out, sizeof out));
  CK("closedir", closedir(d));
  CK("fd closed with it", close(fd));
  fd = open("d/x", O_RDONLY);
  CKP("fdopendir file", d, fdopendir(fd));
  close(fd);
  CKP("fdopendir bad", d, fdopendir(99));
  fd = open("d", O_PATH);
  CKP("fdopendir O_PATH", d, fdopendir(fd));
  close(fd);
  // readdir_r.
  d = opendir("d");
  struct dirent one, *res;
  int cnt = 0, r;
  while (!(r = readdir_r(d, &one, &res)) && res) cnt += res == &one;
  printf("readdir_r %d entries, ends %d %d\n", cnt, r, res == NULL);
  closedir(d);
  // scandir.
  struct dirent **l;
  int m = scandir("d", &l, no_dots, alphasort);
  show("alphasort", m, l);
  m = scandir("d", &l, no_dots, versionsort);
  show("versionsort", m, l);
  m = scandir("d", &l, NULL, alphasort);
  show("all", m, l);
  CK("scandir missing", scandir("none", &l, NULL, alphasort));
  CK("scandir file", scandir("d/x", &l, NULL, alphasort));
  CK("scandirat", (fd = open(".", O_RDONLY), m = scandirat(fd, "d/sub", &l, NULL, alphasort)));
  show("sub", m, l);
  close(fd);
  // getdents and posix_getdents give the same names.
  _Alignas(8) char buf[8192];
  fd = open("d", O_RDONLY);
  int names_seen = 0;
  ssize_t g;
  while ((g = getdents64(fd, (void *)buf, sizeof buf)) > 0)
    for (ssize_t o = 0; o < g; ) { struct dirent64 *x = (void *)(buf + o); names_seen++; o += x->d_reclen; }
  printf("getdents %d end %zd\n", names_seen, g);
  CK("getdents small", (lseek(fd, 0, SEEK_SET), getdents64(fd, (void *)buf, 8)));
  CK("getdents file", getdents64(open("d/x", O_RDONLY), (void *)buf, sizeof buf));
  CK("getdents bad", getdents64(99, (void *)buf, sizeof buf));
  lseek(fd, 0, SEEK_SET);
  names_seen = 0;
  while ((g = posix_getdents(fd, buf, sizeof buf, 0)) > 0)
    for (ssize_t o = 0; o < g; ) { struct posix_dent *x = (void *)(buf + o); names_seen++; o += x->d_reclen; }
  printf("posix_getdents %d end %zd\n", names_seen, g);
  close(fd);
  return 0;
}
