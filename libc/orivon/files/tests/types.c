// d_type as the numbers Linux gives it, and as `st_mode >> 12`.
#define _GNU_SOURCE
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int by_name(const struct dirent **a, const struct dirent **b) { return strcmp((*a)->d_name, (*b)->d_name); }
static int visible(const struct dirent *entry) { return entry->d_name[0] != '.'; }

int main(void) {
  mkdir("t", 0700);
  mkdir("t/dir", 0700);
  close(open("t/file", O_CREAT | O_WRONLY, 0600));
  symlink("file", "t/link");
  mkfifo("t/pipe", 0600);
  printf("numbers %d %d %d %d %d %d\n", DT_UNKNOWN, DT_FIFO, DT_DIR, DT_REG, DT_LNK, DT_SOCK);
  struct dirent **entries;
  int count = scandir("t", &entries, visible, by_name);
  for (int i = 0; i < count; i++) {
    char path[300];
    struct stat status;
    snprintf(path, sizeof path, "t/%s", entries[i]->d_name);
    lstat(path, &status);
    printf("%s %d %d %d\n", entries[i]->d_name, entries[i]->d_type, IFTODT(status.st_mode), DTTOIF(entries[i]->d_type) == (status.st_mode & S_IFMT));
  }
  DIR *folder = opendir("t");
  int sum = 0;
  for (struct dirent *entry; (entry = readdir(folder));)
    if (entry->d_name[0] != '.') sum += entry->d_type == 4 || entry->d_type == 8 || entry->d_type == 10 || entry->d_type == 1;
  printf("read %d\n", sum);
  return 0;
}
