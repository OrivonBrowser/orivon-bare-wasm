// linux: no, there is no /orivon on Linux
// covers: f:opendir f:readdir f:stat
// Every folder that opens from "/" is in the listing of "/", the one the app's files and the picked ones are under among
// them, and a walk down from it ends: the app's own folder does not list it again.
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int found(const char *folder, const char *name, int *type) {
  DIR *at = opendir(folder);
  if (!at) return -1;
  int count = 0;
  for (struct dirent *entry; (entry = readdir(at));)
    if (!strcmp(entry->d_name, name)) count++, *type = entry->d_type;
  closedir(at);
  return count;
}

int main(void) {
  int type = 0, times = found("/", "orivon", &type);
  printf("/ lists orivon: %d, a folder %d\n", times, type == DT_DIR);
  struct stat at;
  printf("stat /orivon: %d\n", !stat("/orivon", &at) && S_ISDIR(at.st_mode));
  times = found("/orivon", "app", &type);
  printf("/orivon lists app: %d, a folder %d\n", times, type == DT_DIR);
  printf("/orivon/app lists orivon: %d\n", found("/orivon/app", "orivon", &type));
  printf("/ lists tmp, dev, proc: %d %d %d\n", found("/", "tmp", &type), found("/", "dev", &type), found("/", "proc", &type));
  return 0;
}
