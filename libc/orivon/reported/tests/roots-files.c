// build: fork
// host: --ship shipped
// covers: f:access f:open f:unlink f:rename f:chmod f:utimensat f:truncate f:link f:creat f:mkdir f:symlink f:faccessat f:fopen
// What a site serves is, to its program, a file of root's that everyone may read: it is told so before it writes (access, the mode, the owner) and by
// each call that would change it. On Linux the same is asked of /usr/bin/env.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *e(long r) {
  if (r >= 0) return "done";
  switch (errno) { case EACCES: return "EACCES"; case EPERM: return "EPERM"; case EROFS: return "EROFS"; case EEXIST: return "EEXIST"; case ENOENT: return "ENOENT"; case ENOTDIR: return "ENOTDIR"; default: return strerror(errno); }
}
#define SAY(what, call) (errno = 0, printf("  %s: %s\n", what, e(call)))

static void look(const char *path) {
  struct stat st = {0}, in = {0};
  SAY("stat", stat(path, &st));
  printf("  a file %d, root's %d %d, others may write %d, all may read %d\n", S_ISREG(st.st_mode), st.st_uid == 0, st.st_gid == 0, !!(st.st_mode & 022), (st.st_mode & 0444) == 0444);
  SAY("access F_OK", access(path, F_OK));
  SAY("access R_OK", access(path, R_OK));
  SAY("access W_OK", access(path, W_OK));
  SAY("access R_OK|W_OK", access(path, R_OK | W_OK));
  SAY("faccessat AT_EACCESS", faccessat(AT_FDCWD, path, W_OK, AT_EACCESS));
  SAY("O_WRONLY", open(path, O_WRONLY));
  SAY("O_RDWR", open(path, O_RDWR));
  SAY("O_RDWR|O_CREAT", open(path, O_RDWR | O_CREAT, 0644));
  SAY("O_WRONLY|O_CREAT|O_TRUNC", open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644));
  SAY("creat", creat(path, 0644));
  SAY("O_WRONLY|O_APPEND", open(path, O_WRONLY | O_APPEND));
  SAY("O_RDONLY|O_TRUNC", open(path, O_RDONLY | O_TRUNC));
  SAY("O_CREAT|O_EXCL", open(path, O_WRONLY | O_CREAT | O_EXCL, 0644));
  SAY("fopen r+", fopen(path, "r+") ? 0 : -1);
  SAY("truncate", truncate(path, 0));
  int fd = open(path, O_RDONLY);
  char b[4] = "";
  printf("  read %d\n", (int)read(fd, b, 4));
  fstat(fd, &in);
  printf("  fstat says the same %d\n", in.st_mode == st.st_mode && in.st_uid == st.st_uid && in.st_size == st.st_size && in.st_ino == st.st_ino && in.st_mtime == st.st_mtime);
  SAY("ftruncate", ftruncate(fd, 0));
  SAY("fchmod", fchmod(fd, 0666));
  SAY("write", write(fd, "x", 1));
  close(fd);
  SAY("chmod", chmod(path, 0666));
  SAY("chown to oneself", chown(path, getuid(), getgid()));
  SAY("utimensat now", utimensat(AT_FDCWD, path, 0, 0));
  struct timespec t[2] = { { 1, 0 }, { 1, 0 } };
  SAY("utimensat 1970", utimensat(AT_FDCWD, path, t, 0));
  SAY("unlink", unlink(path));
  SAY("rename away", rename(path, "taken"));
  close(open("mine", O_WRONLY | O_CREAT, 0644));
  SAY("rename over", rename("mine", path));
  SAY("mkdir", mkdir(path, 0755));
  SAY("symlink", symlink("x", path));
  SAY("link over", link("mine", path));
  if (fork() == 0) { SAY("unlink in a child", unlink(path)); fflush(stdout); _exit(0); }
  wait(0);
  struct stat after = {0};
  stat(path, &after);
  printf("  as it was %d, mine is there %d, taken is not %d\n", after.st_size == st.st_size && after.st_mode == st.st_mode && after.st_mtime == st.st_mtime, access("mine", F_OK) == 0, access("taken", F_OK) != 0);
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  /* Where a site ships files: among the app's, below /usr, and a program that PATH finds. */
  const char *places[] = { "shipped/data.txt", "/usr/share/shipped/data.txt", "/usr/bin/env" };
  for (int i = 0; i < 3; i++) {
    printf("%d\n", i);
    look(access(places[i], F_OK) == 0 ? places[i] : "/usr/bin/env");
  }
  return 0;
}
