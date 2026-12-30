// What a mode refuses, and what access answers about it.
// build: eh
// covers: f:access f:chdir f:euidaccess f:mkdir f:rmdir f:stat f:unlink f:write
#include "common.h"

static void try_open(const char *label, const char *path, int flags) {
  int fd = open(path, flags, 0644);
  printf("%s %s\n", label, err(fd));
  if (fd >= 0) close(fd);
}

int main(void) {
  umask(022);
  workplace("w");
  int fd = open("f", O_CREAT | O_WRONLY, 0644);
  write(fd, "x", 1);
  close(fd);
  printf("read %s write %s exec %s\n", err(access("f", R_OK)), err(access("f", W_OK)), err(access("f", X_OK)));
  chmod("f", 0444);
  try_open("read-only read", "f", O_RDONLY);
  try_open("read-only write", "f", O_WRONLY);
  try_open("read-only truncate", "f", O_WRONLY | O_TRUNC);
  try_open("read-only creat", "f", O_CREAT | O_RDWR);
  try_open("read-only excl", "f", O_CREAT | O_EXCL | O_WRONLY);
  printf("access %s %s\n", err(access("f", R_OK)), err(access("f", W_OK)));
  struct stat st;
  stat("f", &st);
  printf("size kept %ld\n", (long)st.st_size);
  chmod("f", 0);
  try_open("none read", "f", O_RDONLY);
  printf("none exists %s read %s\n", err(access("f", F_OK)), err(access("f", R_OK)));
  printf("eaccess %s euidaccess %s\n", err(eaccess("f", R_OK)), err(euidaccess("f", F_OK)));
  printf("faccessat %s\n", err(faccessat(AT_FDCWD, "f", X_OK, AT_EACCESS)));
  chmod("f", 0755);
  printf("runs %s\n", err(access("f", X_OK)));
  printf("bad mode %s\n", err(access("f", 64)));

  // A file made with a mode that forbids writing is still written by whoever made it.
  int made = open("g", O_CREAT | O_WRONLY, 0400);
  printf("made read-only %s write %zd\n", err(made), write(made, "abc", 3));
  close(made);
  try_open("then", "g", O_WRONLY);
  printf("unlink of read-only %s\n", err(unlink("g")));

  mkdir("d", 0755);
  close(open("d/in", O_CREAT | O_WRONLY, 0644));
  chmod("d", 0555);
  try_open("new name in a read-only folder", "d/new", O_CREAT | O_WRONLY);
  printf("mkdir %s\n", err(mkdir("d/sub", 0755)));
  printf("unlink %s\n", err(unlink("d/in")));
  printf("rename out %s\n", err(rename("d/in", "out")));
  printf("symlink %s\n", err(symlink("x", "d/l")));
  try_open("write inside", "d/in", O_WRONLY);
  chmod("d", 0666);
  try_open("search refused", "d/in", O_RDONLY);
  printf("stat %s\n", err(stat("d/in", &st)));
  printf("chdir %s\n", err(chdir("d")));
  DIR *list = opendir("d");
  printf("list with no search %s\n", list ? "ok" : errname(errno));
  if (list) closedir(list);
  chmod("d", 0111);
  list = opendir("d");
  printf("list with no read %s\n", list ? "ok" : errname(errno));
  try_open("search alone", "d/in", O_RDONLY);
  chmod("d", 0755);
  const char *gone = err(unlink("d/in"));
  printf("unlink %s rmdir %s\n", gone, err(rmdir("d")));
  return 0;
}
