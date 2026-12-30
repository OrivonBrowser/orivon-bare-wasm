// The current folder: chdir, fchdir, getcwd and get_current_dir_name, and what a folder says of its limits.
// build: fork
// covers: f:chdir f:fchdir f:getcwd f:get_current_dir_name f:pathconf f:fpathconf
#include "t.h"
#include <limits.h>
#include <sys/wait.h>

static char start[PATH_MAX];
static void where(const char *what) {
  char b[PATH_MAX];
  if (!getcwd(b, sizeof b)) printf("%s: %s\n", what, en(errno));
  else printf("%s: %s\n", what, !strncmp(b, start, strlen(start)) ? b + strlen(start) : b);
}

int main(void) {
  char b[PATH_MAX];
  mkdir("top", 0755);
  chdir("top");
  getcwd(start, sizeof start);
  printf("start is absolute %d\n", start[0] == '/');
  mkdir("d", 0755); mkdir("d/e", 0755);
  CK("chdir", chdir("d"));
  where("in d");
  CK("chdir e/", chdir("e/"));
  where("in e");
  CK("chdir ..", chdir(".."));
  CK("chdir .", chdir("."));
  where("back in d");
  CK("chdir missing", chdir("none"));
  CK("chdir file", (put("f", ""), chdir("f")));
  CK("chdir empty", chdir(""));
  where("unchanged");
  symlink("e", "l");
  CK("chdir link", chdir("l"));
  where("real name");
  CK("back", chdir(start));
  CK("size 0 buffer", getcwd(b, 0) ? 0 : -1);
  CK("size 1", getcwd(b, 1) ? 0 : -1);
  CK("size short", getcwd(b, strlen(start)) ? 0 : -1);
  CK("size exact", getcwd(b, strlen(start) + 1) ? 0 : -1);
  char *p = getcwd(NULL, 0);
  printf("NULL,0 %d\n", p && !strcmp(p, start));
  free(p);
  p = getcwd(NULL, 4096);
  printf("NULL,4096 %d\n", p && !strcmp(p, start));
  free(p);
  CK("NULL,1", getcwd(NULL, 1) ? 0 : -1);
  p = get_current_dir_name();
  printf("get_current_dir_name %d\n", p && !strcmp(p, start));
  free(p);
  chdir("d");
  setenv("PWD", "/nonsense", 1);
  p = get_current_dir_name();
  printf("a wrong PWD is not believed %d\n", p && strlen(p) > 2 && !strcmp(p + strlen(p) - 2, "/d"));
  free(p);
  chdir("..");
  int d = open("d", O_RDONLY), o = open("d/e", O_PATH), f = open("d/f", O_RDONLY);
  CK("fchdir", fchdir(d));
  where("fchdir d");
  chdir(start);
  CK("fchdir O_PATH", fchdir(o));
  where("fchdir e");
  chdir(start);
  CK("fchdir file", fchdir(f));
  CK("fchdir bad", fchdir(99));
  CK("fchdir -1", fchdir(-1));
  where("unchanged");
  // A child's folder is its own.
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) { chdir("d"); where("child"); fflush(stdout); _exit(0); }
  waitpid(pid, 0, 0);
  where("parent");
  int names[] = {_PC_LINK_MAX, _PC_MAX_CANON, _PC_MAX_INPUT, _PC_NAME_MAX, _PC_PATH_MAX, _PC_PIPE_BUF, _PC_CHOWN_RESTRICTED, _PC_NO_TRUNC, _PC_VDISABLE, _PC_SYNC_IO, _PC_ASYNC_IO, _PC_PRIO_IO, _PC_SOCK_MAXBUF, _PC_FILESIZEBITS, _PC_SYMLINK_MAX, _PC_2_SYMLINKS};
  int checked[] = {_PC_NAME_MAX, _PC_PATH_MAX, _PC_PIPE_BUF, _PC_CHOWN_RESTRICTED, _PC_NO_TRUNC, _PC_VDISABLE, _PC_2_SYMLINKS};
  for (unsigned i = 0; i < sizeof checked / sizeof *checked; i++) {
    errno = 0;
    long a = pathconf("d", checked[i]);
    errno = 0;
    long c = fpathconf(d, checked[i]);
    printf("conf %d: %ld %ld\n", checked[i], a, c);
  }
  int answered = 0;
  for (unsigned i = 0; i < sizeof names / sizeof *names; i++) { errno = 0; pathconf(".", names[i]); answered += errno == 0; errno = 0; fpathconf(0, names[i]); }
  printf("pathconf of all without error %d of %zu\n", answered, sizeof names / sizeof *names);
  CK("pathconf missing", pathconf("none", _PC_NAME_MAX));
  CK("pathconf bad name", pathconf(".", 1000));
  CK("fpathconf bad fd", fpathconf(99, _PC_NAME_MAX));
  CK("fpathconf bad name", fpathconf(0, -1));
  // A current folder that is removed.
  mkdir("z", 0755); chdir("z"); rmdir("../z");
  CKP("getcwd removed", p, getcwd(b, sizeof b));
  CKP("get_current_dir_name removed", p, get_current_dir_name());
  chdir(start);
  return 0;
}
