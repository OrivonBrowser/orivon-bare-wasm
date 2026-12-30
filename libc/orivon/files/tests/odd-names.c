// Names a disk elsewhere would refuse and Linux takes: each is made, listed, read, renamed, linked and removed.
// covers: f:chdir f:close f:getcwd f:link f:mkdir f:read f:rename f:rmdir f:stat f:strdup f:symlink f:unlink f:waitpid f:write
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "errname.h"

extern char **environ;

static const char *names[] = {
  "aux.c", "con", "NUL.txt", "com1", "lpt9.tar.gz", "Prn", "con .h", "a\\b", "\\", "c:x", "Z:", " ", "  ", "a.", "a ", "...",
  "<>:\"|?*", "q?", "st*r", "\x01\x1f", "tab\there", "new\nline", "\xff\xfe", "x\x80y", "caf\xc3\xa9", "cafe\xcc\x81",
  "\xef\x80\xbf", "\xef\x81\x9c", "\xef\x80\x80z", "\xef\x83\xbf", "\xe3\x80\x80", "\xf0\x9f\x92\xa9", "-n", "~", "%41",
};

static void show (const char *name) {
  for (const unsigned char *p = (const unsigned char *) name; *p; p++)
    if (*p >= 32 && *p < 127 && *p != '%') putchar(*p); else printf("%%%02x", *p);
}

static const char *say (int result) { return result == 0 ? "ok" : errname(errno); }

static int by_bytes (const void *a, const void *b) { return strcmp(*(char *const *) a, *(char *const *) b); }

static void list (const char *folder) {
  DIR *dir = opendir(folder);
  if (!dir) { printf("  list %s\n", say(-1)); return; }
  char *found[64]; int count = 0; struct dirent *entry;
  while ((entry = readdir(dir)) && count < 64)
    if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..")) found[count++] = strdup(entry->d_name);
  closedir(dir);
  qsort(found, count, sizeof *found, by_bytes);
  printf("  holds %d:", count);
  for (int i = 0; i < count; i++) { printf(" ["); show(found[i]); printf("]"); free(found[i]); }
  printf("\n");
}

static void one (const char *name) {
  char path[600], other[600], seen[32] = {0};
  struct stat st;
  printf("["); show(name); printf("]\n");
  int fd = open(name, O_CREAT | O_EXCL | O_WRONLY, 0644);
  printf("  create %s\n", say(fd < 0 ? -1 : 0));
  if (fd < 0) return;
  printf("  write %zd\n", write(fd, "data", 4));
  close(fd);
  { const char *told = say(stat(name, &st)); printf("  stat %s size %d\n", told, (int) st.st_size); }
  fd = open(name, O_RDONLY);
  printf("  read %s %zd\n", say(fd < 0 ? -1 : 0), read(fd, seen, sizeof seen - 1));
  close(fd);
  list(".");
  snprintf(other, sizeof other, "%s", "plain");
  printf("  rename away %s", say(rename(name, other)));
  printf(" back %s\n", say(rename(other, name)));
  printf("  link %s", say(link(name, "hard")));
  printf(" unlink %s\n", say(unlink("hard")));
  printf("  symlink to %s", say(symlink(name, "soft")));
  memset(path, 0, sizeof path);
  ssize_t n = readlink("soft", path, sizeof path - 1);
  printf(" reads %zd same %d", n, strcmp(path, name) == 0);
  printf(" through %s\n", say(stat("soft", &st)));
  unlink("soft");
  printf("  delete %s", say(unlink(name)));
  printf(" gone %s\n", say(stat(name, &st)));
  printf("  symlink named so %s", say(symlink("target", name)));
  list(".");
  unlink(name);
  printf("  mkdir %s", say(mkdir(name, 0755)));
  printf(" chdir %s\n", say(chdir(name)));
  char cwd[600] = {0};
  if (getcwd(cwd, sizeof cwd)) { printf("  cwd ends "); show(strrchr(cwd, '/') + 1); printf("\n"); }
  fd = open("inside", O_CREAT | O_WRONLY, 0644); close(fd);
  printf("  out %s", say(chdir("..")));
  snprintf(path, sizeof path, "%s/inside", name);
  printf(" through %s", say(stat(path, &st)));
  unlink(path);
  printf(" rmdir %s\n", say(rmdir(name)));
}

static void program (const char *self, const char *name) {
  char path[600]; char buffer[65536]; ssize_t n;
  snprintf(path, sizeof path, "./%s", name);
  int in = open(self, O_RDONLY), out = open(name, O_CREAT | O_WRONLY | O_TRUNC, 0755);
  while ((n = read(in, buffer, sizeof buffer)) > 0) if (write(out, buffer, n) != n) break;
  close(in); close(out);
  char *argv[] = { path, "child", (char *) name, NULL };
  pid_t pid; int status = -1;
  int error = posix_spawn(&pid, path, NULL, NULL, argv, environ);
  if (error) printf("  spawn %s\n", errname(error));
  else { waitpid(pid, &status, 0); printf("  status %d\n", WEXITSTATUS(status)); }
  unlink(name);
}

int main (int argc, char **argv) {
  setvbuf(stdout, NULL, _IONBF, 0);
  if (argc > 2 && !strcmp(argv[1], "child")) { printf("  child got "); show(argv[2]); printf("\n"); return 0; }
  if (mkdir("work", 0755) || chdir("work")) return 1;
  for (size_t i = 0; i < sizeof names / sizeof *names; i++) one(names[i]);

  printf("lengths\n");
  char name[300];
  memset(name, 'n', sizeof name);
  name[255] = 0;
  int fd = open(name, O_CREAT | O_WRONLY, 0644);
  printf("  255 %s\n", say(fd < 0 ? -1 : 0)); close(fd); unlink(name);
  name[255] = 'n'; name[256] = 0;
  fd = open(name, O_CREAT | O_WRONLY, 0644);
  printf("  256 %s\n", say(fd < 0 ? -1 : 0));

  printf("two spellings\n");
  close(open("caf\xc3\xa9", O_CREAT | O_WRONLY, 0644));
  close(open("cafe\xcc\x81", O_CREAT | O_WRONLY, 0644));
  close(open("Name", O_CREAT | O_WRONLY, 0644));
  close(open("name", O_CREAT | O_WRONLY, 0644));
  list(".");

  printf("programs\n");
  program("/proc/self/exe", "aux");
  program("/proc/self/exe", "a\\b.c");
  program("/proc/self/exe", "\xff prog");
  return 0;
}
