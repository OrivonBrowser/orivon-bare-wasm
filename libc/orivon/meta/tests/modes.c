// What a mode is kept as, the umask, and chmod of every kind.
// build: eh
// covers: f:chmod f:fchmod f:fchmodat f:lchmod f:mkfifo f:rename f:umask f:unlink
#include "common.h"

int main(void) {
  umask(022);
  workplace("w");
  close(open("usual", O_CREAT | O_WRONLY, 0666));
  close(open("private", O_CREAT | O_WRONLY, 0600));
  close(open("program", O_CREAT | O_WRONLY | O_TRUNC, 0777));
  mode_of("usual", "usual");
  mode_of("private", "private");
  mode_of("program", "program");
  printf("umask was %o\n", (unsigned)umask(077));
  close(open("tight", O_CREAT | O_WRONLY, 0666));
  mkdir("tightdir", 0777);
  close(openat(AT_FDCWD, "tight2", O_CREAT | O_WRONLY, 0755));
  mode_of("tight", "tight");
  mode_of("tightdir", "tightdir");
  mode_of("tight2", "tight2");
  umask(0);
  close(open("open", O_CREAT | O_WRONLY, 0666));
  mkdir("opendir", 0777);
  mode_of("open", "open");
  mode_of("opendir", "opendir");
  umask(022);
  // Opening what is there changes no mode.
  close(open("private", O_CREAT | O_WRONLY | O_TRUNC, 0666));
  mode_of("private again", "private");
  printf("chmod %s\n", err(chmod("usual", 0751)));
  mode_of("usual", "usual");
  int fd = open("usual", O_RDONLY);
  printf("fchmod %s\n", err(fchmod(fd, 04755)));
  mode_of("setuid bit", "usual");
  printf("fchmodat %s\n", err(fchmodat(AT_FDCWD, "usual", 01700, 0)));
  mode_of("sticky", "usual");
  struct stat st;
  fstat(fd, &st);
  printf("fstat %o regular %d\n", (unsigned)st.st_mode & 07777, S_ISREG(st.st_mode) != 0);
  close(fd);
  printf("missing %s\n", err(chmod("nothing", 0644)));
  printf("under a file %s\n", err(chmod("usual/x", 0644)));
  symlink("usual", "alias");
  printf("through a link %s\n", err(chmod("alias", 0640)));
  mode_of("target", "usual");
  printf("lchmod of a link %s\n", err(lchmod("alias", 0600)));
  printf("nofollow of a link %s\n", err(fchmodat(AT_FDCWD, "alias", 0600, AT_SYMLINK_NOFOLLOW)));
  lstat("alias", &st);
  printf("link mode %o\n", (unsigned)st.st_mode & 07777);
  printf("rename %s\n", err(rename("usual", "moved")));
  mode_of("moved", "moved");
  printf("unlink %s\n", err(unlink("moved")));
  close(open("moved", O_CREAT | O_WRONLY, 0666));
  mode_of("made again", "moved");
  int shm = open("/dev/shm/meta-modes", O_CREAT | O_RDWR | O_TRUNC, 0600);
  printf("shm %s\n", err(shm));
  mode_of("shm", "/dev/shm/meta-modes");
  printf("shm chmod %s\n", err(chmod("/dev/shm/meta-modes", 0444)));
  mode_of("shm", "/dev/shm/meta-modes");
  unlink("/dev/shm/meta-modes");
  mode_of("tmp", "/tmp");
  mode_of("shm folder", "/dev/shm");
  mode_of("null", "/dev/null");
  printf("chmod null %s\n", err(chmod("/dev/null", 0600)));
  char name[] = "tmpXXXXXX";
  int made = mkstemp(name);
  mode_of("mkstemp", name);
  close(made);
  char dir[] = "dirXXXXXX";
  mode_of("mkdtemp", mkdtemp(dir));
  printf("fifo %s\n", err(mkfifo("pipe", 0666)));
  mode_of("fifo", "pipe");
  return 0;
}
