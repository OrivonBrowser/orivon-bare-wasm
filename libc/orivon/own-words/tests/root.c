// covers: f:chdir f:getcwd f:realpath f:system f:popen f:posix_spawn f:execve f:fchdir
// build: fork
// env: PWD=/orivon/app
// After chdir("/") a program is in / and so is every child, however it is started and whatever $PWD the program was handed.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static void ended(pid_t child) { int status; waitpid(child, &status, 0); if (status) printf("status %x\n", status); }

static void children(void) {
  char line[PATH_MAX] = "";
  puts("system"); system("pwd");
  FILE *p = popen("/bin/pwd", "r");
  fgets(line, sizeof line, p);
  pclose(p);
  printf("popen\n%s", line);
  char *args[] = { "sh", "-c", "pwd; pwd -P; cd . && pwd", 0 };
  pid_t child;
  puts("posix_spawn");
  if (posix_spawn(&child, "/bin/sh", 0, 0, args, environ) == 0) ended(child);
  puts("fork and exec");
  if ((child = fork()) == 0) { execve("/bin/sh", args, environ); _exit(9); }
  ended(child);
  puts("vfork and exec");
  if ((child = vfork()) == 0) { execve("/bin/sh", args, environ); _exit(9); }
  ended(child);
}

static void where(const char *what) {
  char cwd[PATH_MAX] = "", real[PATH_MAX] = "", link[PATH_MAX] = "", up[PATH_MAX] = "";
  getcwd(cwd, sizeof cwd);
  realpath(".", real);
  realpath("..", up);
  readlink("/proc/self/cwd", link, sizeof link - 1);
  char *own = get_current_dir_name();
  printf("%s: getcwd %s realpath %s above %s link %s name %s\n", what, cwd, real, up, link, own ? own : "none");
  free(own);
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  char start[PATH_MAX];
  getcwd(start, sizeof start);
  printf("chdir %d\n", chdir("/"));
  where("in /");
  children();
  struct stat root, here;
  stat("/", &root);
  stat(".", &here);
  printf("one folder %d\n", root.st_dev == here.st_dev && root.st_ino == here.st_ino);
  printf("chdir .. %d\n", chdir(".."));
  where("above /");
  chdir("/tmp");
  int f = open("/", O_RDONLY | O_DIRECTORY);
  printf("fchdir %d\n", fchdir(f));
  close(f);
  where("by its descriptor");
  puts("a child of it"); system("pwd");
  chdir("/tmp/..");
  where("by /tmp/..");
  // Back where it began, by the name it had then.
  int back = chdir(start);
  printf("back %d %d\n", back, strcmp(getcwd(0, 0), start));
  FILE *p = popen("pwd", "r");
  char line[PATH_MAX] = "";
  fgets(line, sizeof line, p);
  pclose(p);
  line[strcspn(line, "\n")] = 0;
  printf("a child is there too %d\n", strcmp(line, start));
  return 0;
}
