// build: fork
// covers: p:/proc/self/exe p:/proc/self/maps p:/proc/self/status p:/proc/cpuinfo p:/proc/meminfo f:shm_open f:sem_open f:getpwuid f:getcwd f:chdir
// What is no file of the site's is there whether or not the site has the files permission: run it in a tab without it too (TABD_GRANTS=none).
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pwd.h>
#include <semaphore.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
static void yes(const char *what, const char *of, int is) { printf("%s%s%s: %s\n", what, *of ? " " : "", of, is ? "yes" : strerror(errno)); }

int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0);
  if (argc > 1) { printf("  started again\n"); return 5; }
  char text[PATH_MAX];
  struct stat st;
  yes("getcwd", "", getcwd(text, sizeof text) && *text == '/');
  yes("stat", ".", stat(".", &st) == 0 && S_ISDIR(st.st_mode));
  const char *files[] = { "/proc/self/exe", "/proc/self/maps", "/proc/self/status", "/proc/self/cmdline", "/proc/cpuinfo", "/proc/meminfo", "/proc/stat", "/etc/passwd", "/etc/hosts", "/dev/null", "/dev/zero", "/dev/urandom" };
  for (int i = 0; i < sizeof files / sizeof *files; i++) {
    int fd = open(files[i], O_RDONLY);
    char byte;
    int n = read(fd, &byte, 1);
    yes("read of", files[i], stat(files[i], &st) == 0 && access(files[i], R_OK) == 0 && fd >= 0 && n == !!strcmp(files[i], "/dev/null"));
    close(fd);
  }
  const char *folders[] = { "/", "/proc", "/proc/self/fd", "/dev", "/dev/shm", "/etc", "/usr", "/usr/bin", "/tmp" };
  for (int i = 0; i < sizeof folders / sizeof *folders; i++) {
    DIR *d = opendir(folders[i]);
    yes("list of", folders[i], stat(folders[i], &st) == 0 && S_ISDIR(st.st_mode) && d && readdir(d));
    if (d) closedir(d);
  }
  yes("nothing there", "", stat("/nothing", &st) < 0 && errno == ENOENT);
  yes("nothing here", "", open("nothing", O_RDONLY) < 0 && errno == ENOENT);
  yes("realpath of", "/proc/self/exe", realpath("/proc/self/exe", text) != 0);
  struct passwd *who = getpwuid(getuid());
  yes("getpwuid", "", who && who->pw_uid == getuid());
  snprintf(text, sizeof text, "/no-files-%d", getpid());
  int fd = shm_open(text, O_CREAT | O_EXCL | O_RDWR, 0600);
  yes("shm_open", "", fd >= 0 && write(fd, "x", 1) == 1);
  shm_unlink(text);
  sem_t *sem = sem_open(text, O_CREAT | O_EXCL, 0600, 1);
  yes("sem_open", "", sem != SEM_FAILED && sem_wait(sem) == 0);
  sem_unlink(text);
  yes("memfd_create", "", (fd = memfd_create("note", 0)) >= 0 && write(fd, "x", 1) == 1);
  char here[PATH_MAX];
  getcwd(here, sizeof here);
  yes("chdir", "/dev/shm", chdir("/dev/shm") == 0);
  yes("chdir", "/", chdir("/") == 0);
  yes("chdir", "back", chdir(here) == 0);
  pid_t p = -1;
  int status = -1;
  char *again[] = { argv[0], "again", 0 };
  int err = posix_spawn(&p, "/proc/self/exe", 0, 0, again, environ);
  waitpid(p, &status, 0);
  printf("posix_spawn of itself: %d, status %d\n", err, WEXITSTATUS(status));
  return 0;
}
