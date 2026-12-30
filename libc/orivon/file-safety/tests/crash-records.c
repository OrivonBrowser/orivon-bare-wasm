// covers: f:fsync f:rename f:link f:symlink f:chmod f:utimes o:O_APPEND
// args: run
// What a program told is safe stays: records appended with fsync, a file replaced through rename, and the mode, links and time of files. `write`
// goes on until it is killed, printing each number only after its fsync; `check <record> <meta>` judges what is there; `run` does three rounds itself.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

static unsigned char buf[300000];

static int body(int i, int salt) {
  int len = 32 + (int)((unsigned)(i * 7919 + salt) % 6000);
  if (salt && i % 13 == 0) len += 200000;
  memset(buf, ' ', 32);
  sprintf((char *)buf, "%010d %010d", i, len);
  for (int k = 32; k < len; k++) buf[k] = (unsigned char)(i + k * 3 + salt);
  return len;
}

/* Whole records from the start of the log; the byte after the last one is in *end. */
static int records(off_t *end) {
  static unsigned char want[300000];
  int fd = open("log", O_RDONLY), n = 0;
  off_t at = 0;
  if (fd < 0) { *end = 0; return 0; }
  for (;;) {
    int len = body(n, 0);
    memcpy(want, buf, len);
    if (pread(fd, buf, len, at) != len || memcmp(want, buf, len)) break;
    at += len; n++;
  }
  close(fd);
  *end = at;
  return n;
}

static void syncdir(void) { int d = open(".", O_RDONLY); if (d >= 0) { fsync(d); close(d); } }

static int fail(const char *what, int i) { printf("BAD %s %d errno=%d\n", what, i, errno); return 1; }

/* `told` lists the files whose meta line was printed, as "0,5,15". */
static int check(int safe, const char *told) {
  off_t end;
  int n = records(&end), bad = 0;
  struct stat st;
  if (n <= safe) bad |= fail("log lost a record told safe: has", n);
  int fd = open("safe", O_RDONLY);
  if (fd < 0) { if (safe >= 0) bad |= fail("the replaced file is gone, version", safe); }
  else {
    static unsigned char got[300000];
    ssize_t r = read(fd, got, sizeof got);
    int v = -1, len = 0;
    if (r < 32 || sscanf((char *)got, "%d %d", &v, &len) != 2) bad |= fail("the replaced file is half, bytes", (int)r);
    else {
      body(v, 1);
      if (r != len || memcmp(got, buf, len)) bad |= fail("the replaced file is mixed, version", v);
      if (v < safe) bad |= fail("the replaced file went back to version", v);
    }
    close(fd);
  }
  for (const char *p = told; *p; p += strcspn(p, ","), p += *p == ',') {
    int i = atoi(p);
    char name[32], other[40], link_[40], to[64] = "";
    sprintf(name, "m%d", i); sprintf(other, "m%d.l", i); sprintf(link_, "s%d", i);
    if (stat(name, &st)) { bad |= fail("file told safe is gone", i); continue; }
    if ((st.st_mode & 07777) != 0600) bad |= fail("mode lost, is", st.st_mode & 07777);
    if (st.st_mtime != 1000000000 + i) bad |= fail("time lost on", i);
    if (st.st_nlink != 2) bad |= fail("second name lost, nlink", (int)st.st_nlink);
    if (stat(other, &st) || st.st_size != 5) bad |= fail("second name gone", i);
    if (readlink(link_, to, sizeof to - 1) < 0 || strcmp(to, name)) bad |= fail("symlink lost", i);
  }
  printf("checked %d\n", bad);
  return bad;
}

static int writer(int rounds) {
  off_t end;
  int n = records(&end);
  int fd = open("log", O_WRONLY | O_CREAT, 0644);
  if (fd < 0 || ftruncate(fd, end)) return fail("open log", n);
  close(fd);
  fd = open("log", O_WRONLY | O_APPEND);
  for (int i = n; rounds < 0 || i < n + rounds; i++) {
    int len = body(i, 0);
    if (write(fd, buf, len) != len) return fail("append", i);
    if (fsync(fd)) return fail("fsync log", i);
    len = body(i, 1);
    int t = open("safe.tmp", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (t < 0 || write(t, buf, len) != len || fsync(t) || close(t)) return fail("write tmp", i);
    if (rename("safe.tmp", "safe")) return fail("rename", i);
    syncdir();
    printf("safe %d\n", i);
    if (i % 5 == 0) {
      char name[32], other[40], link_[40];
      sprintf(name, "m%d", i); sprintf(other, "m%d.l", i); sprintf(link_, "s%d", i);
      unlink(name); unlink(other); unlink(link_);
      int m = open(name, O_WRONLY | O_CREAT | O_EXCL, 0640);
      struct timeval tv[2] = {{1000000000 + i, 0}, {1000000000 + i, 0}};
      if (m < 0 || write(m, "hello", 5) != 5 || chmod(name, 0600) || link(name, other) || symlink(name, link_) || utimes(name, tv) || fsync(m) || close(m)) return fail("meta", i);
      syncdir();
      printf("meta %d\n", i);
    }
    fflush(stdout);
  }
  return 0;
}

int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0);
  mkdir("crash", 0755);
  if (chdir("crash")) return fail("chdir", 0);
  if (argc > 1 && !strcmp(argv[1], "write")) return writer(-1);
  if (argc > 3 && !strcmp(argv[1], "check")) return check(atoi(argv[2]), argv[3]);
  int bad = 0;
  for (int round = 0; round < 3 && !bad; round++) { bad |= writer(7); bad |= check(7 * round + 6, "0"); }
  return bad;
}
