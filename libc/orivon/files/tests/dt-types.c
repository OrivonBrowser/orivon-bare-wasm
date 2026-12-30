// build: eh
// What ls and find do with a type: IFTODT on the whole st_mode, DTTOIF back, and what readdir says of the same names.
// covers: f:lstat f:stat
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *kind(int t) {
  return t == DT_DIR ? "dir" : t == DT_REG ? "file" : t == DT_LNK ? "link" : t == DT_FIFO ? "fifo" : t == DT_CHR ? "char" : t == DT_UNKNOWN ? "unknown" : "other";
}

int main(void) {
  static const char *names[] = {"d", "f", "l", "p"};
  struct stat st;
  mkdir("d", 0755);
  close(open("f", O_CREAT | O_WRONLY, 0644));
  symlink("f", "l");
  mkfifo("p", 0644);
  for (int i = 0; i < 4; i++) {
    if (lstat(names[i], &st)) { perror(names[i]); return 1; }
    int t = IFTODT(st.st_mode);
    printf("%s: %s back %d\n", names[i], kind(t), (DTTOIF(t) & S_IFMT) == (st.st_mode & S_IFMT));
  }
  printf("/dev/null: %s\n", stat("/dev/null", &st) ? "none" : kind(IFTODT(st.st_mode)));
  DIR *dir = opendir(".");
  if (!dir) return 1;
  int seen[4] = {0};
  for (struct dirent *e; (e = readdir(dir));)
    for (int i = 0; i < 4; i++)
      if (e->d_name[0] == names[i][0] && !e->d_name[1]) seen[i] = e->d_type;
  closedir(dir);
  for (int i = 0; i < 4; i++) printf("readdir %s: %s\n", names[i], kind(seen[i]));
  return 0;
}
