// <dirent.h> gives the file types of an entry and no other system's names: a configure script greps the preprocessed
// header for members such as d_namlen, and takes one it finds for a member of struct dirent.
#include <dirent.h>
#ifdef __WASI_FILETYPE_UNKNOWN
#define LEAKED 1
#else
#define LEAKED 0
#endif
#include <stdio.h>

int main(void) {
  printf("%d %d %d %d\n", DT_REG != DT_DIR, DT_FIFO != DT_SOCK, DT_LNK != DT_CHR, DT_UNKNOWN);
  DIR *dir = opendir(".");
  if (!dir) return 1;
  for (struct dirent *e; (e = readdir(dir));)
    if (e->d_name[0] == '.' && !e->d_name[1]) printf(". is a directory: %d\n", e->d_type == DT_DIR);
  closedir(dir);
  printf("names of another system: %d\n", LEAKED);
  return 0;
}
