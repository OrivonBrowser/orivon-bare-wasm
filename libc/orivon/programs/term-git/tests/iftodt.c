// What ls and gnulib ask: the directory entry type of a whole st_mode, and the listing of a folder through stat.
// covers: f:lstat
#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *type (int d) {
  return d == DT_DIR ? "dir" : d == DT_REG ? "file" : d == DT_LNK ? "link" : d == DT_FIFO ? "fifo" : "other";
}

static void show (const char *path) {
  struct stat st;
  if (lstat(path, &st)) { perror(path); return; }
  printf("%s %s\n", path, type(IFTODT(st.st_mode)));
}

int main (void) {
  mkdir("d", 0755);
  FILE *f = fopen("f", "w");
  fclose(f);
  symlink("f", "l");
  mkfifo("p", 0644);
  show("d");
  show("f");
  show("l");
  show("p");
  printf("%d %d %d\n", IFTODT(S_IFDIR | 0755) == DT_DIR, IFTODT(S_IFREG | 04755) == DT_REG, IFTODT(S_IFCHR | 0600) == DT_CHR);
  printf("%d %d\n", S_ISDIR(DTTOIF(DT_DIR)), IFTODT(DTTOIF(DT_LNK)) == DT_LNK);
  return 0;
}
