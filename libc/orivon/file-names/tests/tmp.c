// /tmp: files and folders of every kind, the temporary-name functions, and shared between a program and the one it starts.
// build: fork
// covers: p:/tmp
#include <dirent.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "say.h"
int main(void) {
  struct stat s; R("stat", stat("/tmp", &s)); T("a folder", S_ISDIR(s.st_mode)); T("writable", !access("/tmp", W_OK | R_OK | X_OK));
  char t[] = "/tmp/rf2XXXXXX"; int fd = mkstemp(t); T("mkstemp", fd >= 0); R("write", write(fd, "data", 4)); fstat(fd, &s); R("size", s.st_size);
  { char d[] = "/tmp/rf2dXXXXXX"; T("mkdtemp", mkdtemp(d) != NULL); char p[128]; snprintf(p, sizeof p, "%s/a", d); close(open(p, O_CREAT | O_WRONLY, 0644)); char q[128]; snprintf(q, sizeof q, "%s/b", d);
    R("rename inside", rename(p, q)); R("symlink", symlink("b", p)); R("through link", access(p, F_OK)); R("hard link", link(q, "/tmp/rf2-hard")); R("from tmp to the work folder", rename("/tmp/rf2-hard", "rf2-moved") == 0 || errno == EXDEV);
    DIR *h = opendir(d); int n = 0; struct dirent *e; while ((e = readdir(h))) if (e->d_name[0] != '.') n++; closedir(h); R("listed", n);
    pid_t c = fork(); if (!c) { R("child sees", access(q, F_OK)); int w = open(t, O_WRONLY | O_APPEND); write(w, "+child", 6); _exit(0); } waitpid(c, 0, 0);
    char x[32] = {0}; pread(fd, x, 31, 0); printf("after child: %s\n", x); unlink(p); unlink(q); R("rmdir", rmdir(d)); unlink("rf2-moved"); }
  { FILE *f = tmpfile(); T("tmpfile", f != NULL); fputs("abc", f); rewind(f); char x[8] = {0}; T("read back", fgets(x, 8, f) && !strcmp(x, "abc")); fclose(f); }
  { int o = open("/tmp", O_TMPFILE | O_RDWR, 0600); printf("O_TMPFILE: %s\n", o >= 0 ? "works" : en(errno)); }
  { char n[] = "/tmp/rf2sXXXXXX.txt"; int f = mkstemps(n, 4); T("mkstemps", f >= 0); T("suffix kept", !strcmp(n + strlen(n) - 4, ".txt")); unlink(n); close(f); }
  R("open unlinked", unlink(t)); char x[5] = {0}; R("still readable", pread(fd, x, 4, 0)); close(fd);
  R("rmdir tmp", rmdir("/tmp/nothere"));
  return 0;
}
