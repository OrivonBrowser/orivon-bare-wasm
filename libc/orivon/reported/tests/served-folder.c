// build: fork
// host: --ship shipped
// covers: f:mkdir f:opendir f:readdir f:rename f:rmdir f:chdir f:symlink f:mkstemp
// A folder that a site serves files in is a folder of the program's: it makes files and folders there, which are listed beside the site's. On Linux
// the folders are made first, with a file each.
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *e(long r) {
  if (r >= 0) return "done";
  switch (errno) { case EEXIST: return "EEXIST"; case ENOENT: return "ENOENT"; case ENOTDIR: return "ENOTDIR"; case ENOTEMPTY: return "ENOTEMPTY"; case EISDIR: return "EISDIR"; default: return strerror(errno); }
}
#define SAY(what, call) (errno = 0, printf("%s: %s\n", what, e(call)))
static int order(const void *a, const void *b) { return strcmp(*(char **)a, *(char **)b); }
static void list(const char *path) {
  char *names[64];
  int n = 0;
  DIR *d = opendir(path);
  if (!d) { printf("list %s: %s\n", path, strerror(errno)); return; }
  for (struct dirent *at; (at = readdir(d));) if (at->d_name[0] != '.' && n < 64) names[n++] = strdup(at->d_name);
  closedir(d);
  qsort(names, n, sizeof *names, order);
  printf("list %s:", path);
  for (int i = 0; i < n; i++) printf(" %s", names[i]);
  puts("");
}
static int put(const char *path, const char *text) {
  int f = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (f < 0) return -1;
  int n = write(f, text, strlen(text));
  return close(f) < 0 || n < 0 ? -1 : 0;
}
static void show(const char *path) {
  char b[64] = "";
  int f = open(path, O_RDONLY), n = f < 0 ? -1 : read(f, b, 63);
  printf("read %s: %s\n", path, n < 0 ? strerror(errno) : b);
  close(f);
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  if (access("shipped/data.txt", F_OK) < 0) { mkdir("shipped", 0755); mkdir("shipped/deep", 0755); mkdir("shipped/deep/er", 0755); put("shipped/data.txt", "data"); put("shipped/deep/er/more.txt", "more"); }
  struct stat st;
  SAY("stat", stat("shipped", &st));
  printf("a folder %d, mine %d, mode %o\n", S_ISDIR(st.st_mode), st.st_uid == getuid(), st.st_mode & 07777);
  SAY("access W_OK", access("shipped", W_OK | X_OK));
  list("shipped");
  SAY("mkdir of it", mkdir("shipped", 0755));
  SAY("mkdir of one in it", mkdir("shipped/deep", 0755));
  SAY("mkdir in one that is not there", mkdir("shipped/no/x", 0755));
  SAY("a new file in the deepest", put("shipped/deep/er/new", "new"));
  show("shipped/deep/er/new");
  show("shipped/deep/er/more.txt");
  list("shipped/deep/er"); list("shipped/deep"); list("shipped");
  SAY("a new folder in it", mkdir("shipped/deep/own", 0755));
  SAY("a file in that", put("shipped/deep/own/f", "f"));
  SAY("a link in it", symlink("er/more.txt", "shipped/deep/link"));
  show("shipped/deep/link");
  char t[] = "shipped/tXXXXXX";
  int f = mkstemp(t);
  SAY("mkstemp in it", f); close(f); SAY("  removed", unlink(t));
  SAY("rename into it", (put("outside", "from outside"), rename("outside", "shipped/deep/inside")));
  show("shipped/deep/inside");
  SAY("rename out of it", rename("shipped/deep/inside", "outside"));
  list("shipped/deep");
  int s = system("mkdir -p shipped/deep/er shipped/deep/er/a/b && echo shell > shipped/deep/er/a/b/c && cat shipped/deep/er/a/b/c && cp shipped/data.txt shipped/deep/copy && echo ' more' >> shipped/deep/copy");
  printf("the shell: %d\n", WEXITSTATUS(s));
  show("shipped/deep/copy");
  if (fork() == 0) { SAY("chdir in a child", chdir("shipped/deep/er")); SAY("  a file there", put("here", "here")); list("."); show("../../data.txt"); fflush(stdout); _exit(0); }
  wait(0);
  char at[PATH_MAX], *real = realpath("shipped/deep/er", at);
  SAY("chdir", chdir("shipped/deep"));
  printf("getcwd is realpath's folder %d\n", real && getcwd(at + strlen(at) + 1, 512) != 0);
  SAY("a file by a relative name", put("rel", "rel")); show("rel");
  SAY("remove it", unlink("rel"));
  chdir("../..");
  SAY("rmdir of a folder with files in it", rmdir("shipped/deep/er"));
  SAY("rmdir of the folder above", rmdir("shipped/deep"));
  SAY("open of the folder to write", open("shipped/deep", O_WRONLY));
  SAY("unlink of the folder is refused", unlink("shipped/deep") < 0 ? 0 : -1);
  list("shipped/deep/er"); list("shipped/deep"); list("shipped");
  return 0;
}
