// covers: f:readdir_r
// readdir_r into a buffer sized as readdir_r(3) says, offsetof(struct dirent, d_name) + NAME_MAX + 1: no byte past it is written,
// whatever the names' lengths. A buffer the compiler knows is a whole struct gets d_reclen too.
#define _GNU_SOURCE
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void) {
  char name[NAME_MAX + 1];
  memset(name, 'x', NAME_MAX);
  name[NAME_MAX] = 0;
  mkdir("d", 0755);
  chdir("d");
  close(open("a", O_CREAT | O_WRONLY, 0644));
  close(open(name, O_CREAT | O_WRONLY, 0644));
  size_t size = offsetof(struct dirent, d_name) + NAME_MAX + 1;
  unsigned char *room = malloc(size + 64);
  struct dirent *volatile entry = (struct dirent *)room;
  struct dirent *result;
  DIR *here = opendir(".");
  int seen = 0, past = 0, longest = 0;
  for (;;) {
    memset(room, 0x5a, size + 64);
    if (readdir_r(here, entry, &result) || !result) break;
    seen++;
    if ((int)strlen(result->d_name) > longest) longest = strlen(result->d_name);
    for (size_t i = size; i < size + 64; i++) past += room[i] != 0x5a;
  }
  printf("entries %d, longest name %d, bytes written past the buffer %d\n", seen, longest, past);
  static struct dirent whole;
  rewinddir(here);
  int sound = 1;
  while (!readdir_r(here, &whole, &result) && result) sound = sound && whole.d_reclen > strlen(whole.d_name) && whole.d_reclen <= sizeof whole + 8;
  printf("a whole struct has its d_reclen: %d\n", sound);
  unlink("a");
  unlink(name);
  return 0;
}
