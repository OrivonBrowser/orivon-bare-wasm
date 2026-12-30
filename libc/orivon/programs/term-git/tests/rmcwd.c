// What Vim's delete(dir, "rf") does after a chdir into the folder and back out, then writes a file beside it.
// covers: f:getcwd f:rmdir f:unlink
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void create (const char *name) {
  FILE *f = fopen(name, "w");
  printf("%s %s\n", name, f ? "made" : strerror(errno));
  if (f) fclose(f);
}

int main (void) {
  char where[4096];
  mkdir("w", 0755);
  chdir("w");
  mkdir("d", 0755);
  chdir("d");
  create("a");
  chdir("..");
  DIR *dir = opendir("d");
  struct dirent *entry;
  while ((entry = readdir(dir)))
    if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..")) { snprintf(where, sizeof where, "d/%s", entry->d_name); printf("unlink %s %d\n", entry->d_name, unlink(where)); }
  closedir(dir);
  printf("rmdir %d\n", rmdir("d"));
  create("b");
  create("./c");

  // What getcwd says after going through `..` and a link.
  char cwd[4096], top[4096];
  getcwd(top, sizeof top);
  mkdir("e", 0755);
  mkdir("e/f", 0755);
  symlink("e/f", "l");
  chdir("e/f/../../e");
  printf("dots %s\n", getcwd(cwd, sizeof cwd) + strlen(top));
  chdir(top);
  chdir("l");
  printf("link %s\n", getcwd(cwd, sizeof cwd) + strlen(top));
  chdir("..");
  printf("up %s\n", getcwd(cwd, sizeof cwd) + strlen(top));
  return 0;
}
