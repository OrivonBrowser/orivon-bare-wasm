// build: fork
// covers: p:/proc/self/exe p:/proc/self/fd/0 p:/proc/self/cmdline f:readlink f:realpath f:getauxval f:fexecve f:posix_spawn f:posix_spawnp f:execv f:access
// /proc/self/exe leads to the file the program was started from, which is there to be looked at, read and started again, as Qt, Go, Java
// and busybox do. Prints relations, since the program's path is another on each computer.
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <limits.h>
#include <pthread.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
extern char *program_invocation_name, *program_invocation_short_name;

static char exe[PATH_MAX];
static const char *led(const char *path) {
  static char to[PATH_MAX];
  ssize_t n = readlink(path, to, sizeof to - 1);
  if (n < 0) return strerror(errno);
  to[n] = 0;
  return to;
}
static void yes(const char *what, int is) { printf("%s: %s\n", what, is ? "yes" : "no"); }
static void did(const char *what, long r) { printf("%s: %s\n", what, r < 0 ? strerror(errno) : "done"); }

/* Started again as `name child <how> <exe>`: says whether it is the same file. */
static int child(char **argv) {
  const char *aux = (const char *)getauxval(AT_EXECFN);
  char *base = strrchr(argv[0], '/');
  printf("  child by %s: same file %d, argv0 %d, short name %d, AT_EXECFN %d\n", argv[2], !strcmp(led("/proc/self/exe"), argv[3]),
    !strcmp(program_invocation_name, argv[0]), !strcmp(program_invocation_short_name, base ? base + 1 : argv[0]), aux != 0 && *aux != 0);
  fflush(stdout);
  return 7;
}
static void ended(pid_t p) {
  int s = -1;
  if (p < 0 || waitpid(p, &s, 0) != p) { printf("  wait: %s\n", strerror(errno)); return; }
  printf("  status %d\n", WIFEXITED(s) ? WEXITSTATUS(s) : -WTERMSIG(s));
}
static void *in_thread(void *want) { return (void *)(long)(!strcmp(led("/proc/self/exe"), want) && !strcmp(led("/proc/thread-self/exe"), want)); }

int main(int argc, char **argv) {
  if (argc > 3 && !strcmp(argv[1], "child")) return child(argv);
  if (argc > 1 && !strcmp(argv[1], "gone")) {
    char want[PATH_MAX];
    snprintf(want, sizeof want, "%s", led("/proc/self/exe"));
    did("  remove it while it runs", unlink(argv[2]));
    strcat(want, " (deleted)");
    yes("  its link says (deleted)", !strcmp(led("/proc/self/exe"), want));
    struct stat st;
    yes("  its link still leads to it", stat("/proc/self/exe", &st) == 0 && st.st_size > 1000 && st.st_nlink == 0);
    fflush(stdout);
    char *again[] = { argv[2], "child", "the link of a removed file", want, 0 };
    execv("/proc/self/exe", again);
    did("  exec of a removed file", -1);
    return 3;
  }
  setvbuf(stdout, 0, _IOLBF, 0);
  char path[PATH_MAX], text[PATH_MAX];
  snprintf(exe, sizeof exe, "%s", led("/proc/self/exe"));
  yes("the link is an absolute path", exe[0] == '/');
  char a[PATH_MAX], b[PATH_MAX];
  strcpy(a, exe); strcpy(b, argv[0]);
  yes("it ends as argv[0] does", !strcmp(basename(a), basename(b)));

  struct stat by, at, self;
  yes("stat of the path", stat(exe, &by) == 0 && S_ISREG(by.st_mode) && by.st_size > 1000);
  yes("stat through the link", stat("/proc/self/exe", &self) == 0 && S_ISREG(self.st_mode));
  yes("they are one file", by.st_ino == self.st_ino && by.st_dev == self.st_dev && by.st_size == self.st_size && by.st_mode == self.st_mode && by.st_mtime == self.st_mtime);
  yes("lstat says a link", lstat("/proc/self/exe", &at) == 0 && S_ISLNK(at.st_mode) && (at.st_mode & 0777) == 0777);
  did("access X_OK of the path", access(exe, X_OK));
  did("access X_OK of the link", access("/proc/self/exe", X_OK));
  did("access W_OK of the link", access("/proc/self/exe", W_OK) == 0 || errno == EACCES || errno == ETXTBSY || errno == EROFS ? 0 : -1);
  char *real = realpath("/proc/self/exe", 0);
  yes("realpath of the link", real && !strcmp(real, exe));
  real = realpath(exe, 0);
  yes("realpath of the path", real && !strcmp(real, exe));
  strcpy(a, exe);
  char *folder = dirname(a);
  yes("its folder is one", stat(folder, &at) == 0 && S_ISDIR(at.st_mode));
  DIR *d = opendir(folder);
  int found = 0;
  strcpy(b, exe);
  for (struct dirent *e; d && (e = readdir(d));) found |= !strcmp(e->d_name, basename(b)), strcpy(b, exe);
  if (d) closedir(d);
  yes("its folder lists it", found || !folder[1]); /* the root is listed without what the site serves in it */

  char four[8] = "";
  printf("readlink into 4 bytes: %zd\n", readlink("/proc/self/exe", four, 4));
  yes("  and those are its first", !strncmp(four, exe, 4) && four[4] == 0);
  did("readlink into 0 bytes", readlink("/proc/self/exe", four, 0));
  did("readlink with a slash after it", readlink("/proc/self/exe/", four, 4));

  int one = open("/proc/self/exe", O_RDONLY | O_CLOEXEC), two = open(exe, O_RDONLY | O_CLOEXEC);
  char x[4096] = "x", y[4096] = "y";
  yes("read through the link and by the path: the same", one >= 0 && two >= 0 && read(one, x, sizeof x) == sizeof x && read(two, y, sizeof y) == sizeof y && !memcmp(x, y, sizeof x));
  yes("the end of it as well", pread(one, x, 100, by.st_size - 100) == 100 && pread(two, y, 100, by.st_size - 100) == 100 && !memcmp(x, y, 100));
  snprintf(path, sizeof path, "/proc/self/fd/%d", one);
  yes("the open file's link names it", !strcmp(led(path), exe));
  yes("fstat is stat", fstat(one, &at) == 0 && at.st_ino == by.st_ino && at.st_size == by.st_size);
  yes("no writing to it", open("/proc/self/exe", O_WRONLY) < 0);
  int nofollow = open("/proc/self/exe", O_RDONLY | O_NOFOLLOW);
  int nofollow_errno = errno;
  yes("open with O_NOFOLLOW is ELOOP", nofollow < 0 && nofollow_errno == ELOOP);
  int as_path = open("/proc/self/exe", O_PATH | O_NOFOLLOW);
  int n = readlinkat(as_path, "", text, sizeof text - 1);
  yes("readlinkat of the link held by O_PATH", n > 0 && (text[n] = 0, !strcmp(text, exe)));
  yes("no removing the link", unlink("/proc/self/exe") < 0);
  did("make the link", symlink("x", "/proc/self/exe"));

  snprintf(path, sizeof path, "/proc/%d/exe", getpid());
  yes("by the process's number", !strcmp(led(path), exe));
  snprintf(path, sizeof path, "/proc/self/task/%d/exe", getpid());
  yes("by the thread's number", !strcmp(led(path), exe));
  yes("by a folder held open", (n = readlinkat(open("/proc/self", O_DIRECTORY), "exe", text, sizeof text - 1)) > 0 && (text[n] = 0, !strcmp(text, exe)));
  did("a process that is not there", readlink("/proc/99999999/exe", text, 9));
  pthread_t t;
  void *same = 0;
  pthread_create(&t, 0, in_thread, exe);
  pthread_join(t, &same);
  yes("from a thread", same != 0);

  /* Started again, each way there is. */
  char me[64], *again[] = { argv[0], "child", 0, exe, 0 };
  pid_t p;
  int err;
  again[2] = "execv of the link";
  if ((p = fork()) == 0) { execv("/proc/self/exe", again); _exit(errno); }
  ended(p);
  again[2] = "execv of the path";
  if ((p = fork()) == 0) { execv(exe, again); _exit(errno); }
  ended(p);
  again[2] = "execv of the parent's link";
  snprintf(me, sizeof me, "/proc/%d/exe", getpid());
  if ((p = fork()) == 0) { execv(me, again); _exit(errno); }
  ended(p);
  again[2] = "fexecve";
  if ((p = fork()) == 0) { fexecve(two, again, environ); _exit(errno); }
  ended(p);
  again[2] = "posix_spawn of the link";
  p = -1; err = posix_spawn(&p, "/proc/self/exe", 0, 0, again, environ);
  ended(p);
  printf("posix_spawn: %d\n", err);
  again[2] = "posix_spawnp of the path";
  p = -1; err = posix_spawnp(&p, exe, 0, 0, again, environ);
  ended(p);
  printf("posix_spawnp: %d\n", err);
  snprintf(text, sizeof text, "exec '%s' child 'a shell' '%s'", exe, exe);
  int s = system(text);
  printf("  status %d\n", WEXITSTATUS(s));
  snprintf(text, sizeof text, "exec /proc/%d/exe child 'a shell, by the link' '%s'", getpid(), exe);
  s = system(text);
  printf("  status %d\n", WEXITSTATUS(s));

  /* By a link, from elsewhere, and a copy that is moved or removed while it runs. */
  did("a link to it", symlink(exe, "other"));
  again[0] = "./other"; again[2] = "a link of another name";
  if ((p = fork()) == 0) { execv("./other", again); _exit(errno); }
  ended(p);
  mkdir("deep", 0755);
  yes("chdir", chdir("deep") == 0 && getcwd(path, sizeof path) && !strcmp(led("/proc/self/cwd"), path));
  yes("the link from another folder", !strcmp(led("/proc/self/exe"), exe));
  again[0] = argv[0]; again[2] = "the link from another folder";
  if ((p = fork()) == 0) { execv("/proc/self/exe", again); _exit(errno); }
  ended(p);
  chdir("..");
  int from = open("/proc/self/exe", O_RDONLY), to = open("copy", O_WRONLY | O_CREAT | O_TRUNC, 0755);
  static char block[1 << 16];
  long all = 0;
  for (ssize_t got; (got = read(from, block, sizeof block)) > 0;) all += write(to, block, got);
  close(from); close(to);
  yes("copied whole", all == by.st_size);
  realpath("copy", path);
  again[0] = "./copy"; again[2] = "a copy"; again[3] = path;
  if ((p = fork()) == 0) { execv("./copy", again); _exit(errno); }
  ended(p);
  char *gone[] = { "./copy", "gone", "copy", 0 };
  if ((p = fork()) == 0) { execv("./copy", gone); _exit(errno); }
  ended(p);

  /* What the other links of the folder say. */
  char here[PATH_MAX];
  getcwd(here, sizeof here);
  if (!here[1]) *here = 0; /* the root */
  int file = open("a file", O_RDWR | O_CREAT | O_CLOEXEC, 0644);
  snprintf(text, sizeof text, "%s/a file", here);
  snprintf(path, sizeof path, "/proc/self/fd/%d", file);
  yes("an open file's link", !strcmp(led(path), text));
  rename("a file", "moved");
  snprintf(text, sizeof text, "%s/moved", here);
  yes("  once it is moved", !strcmp(led(path), text));
  unlink("moved");
  strcat(text, " (deleted)");
  yes("  once it is removed", !strcmp(led(path), text));
  write(file, "kept", 4);
  int more = open(path, O_RDONLY);
  yes("  and opened again by it", more >= 0 && read(more, block, 9) == 4 && !memcmp(block, "kept", 4));
  yes("the root's link", !strcmp(led("/proc/self/root"), "/"));
  return 0;
}
