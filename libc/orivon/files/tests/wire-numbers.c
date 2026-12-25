// linux: no, the plain symbols' own numbers, which objects built elsewhere pass, are not Linux's
// The plain symbols keep what they meant: a program built here may link objects that call them with those numbers and that
// read the earlier struct dirent, as Rust's libc crate and the prebuilt C++ library do.
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#define WIRE_CREAT 0x1000
#define WIRE_EXCL 0x4000
#define WIRE_RDONLY 0x04000000
#define WIRE_WRONLY 0x10000000
#define WIRE_NONBLOCK 4
#define WIRE_SHUT_WR 2

struct old_dirent {
  unsigned long long d_ino;
  unsigned char d_type;
  char d_name[];
};

int plain_open(const char *, int, ...) __asm__("open");
int plain_fcntl(int, int, ...) __asm__("fcntl");
int plain_shutdown(int, int) __asm__("shutdown");
void *plain_opendir(const char *) __asm__("opendir");
struct old_dirent *plain_readdir(void *) __asm__("readdir");

int main(void) {
  mkdir("d", 0700);
  int fd = plain_open("d/file", WIRE_WRONLY | WIRE_CREAT | WIRE_EXCL, 0600);
  printf("made %d\n", fd >= 0);
  printf("writes %d reads %d\n", write(fd, "x", 1) == 1, read(fd, &fd, 1) >= 0);
  fd = plain_open("d/file", WIRE_RDONLY | WIRE_NONBLOCK);
  printf("flags %d\n", plain_fcntl(fd, 3) == (WIRE_RDONLY | WIRE_NONBLOCK));
  printf("seen as %d %d\n", fcntl(fd, F_GETFL) & O_ACCMODE, !!(fcntl(fd, F_GETFL) & O_NONBLOCK));
  int ends[2];
  socketpair(AF_UNIX, SOCK_STREAM, 0, ends);
  printf("shut %d sends %d\n", plain_shutdown(ends[0], WIRE_SHUT_WR), send(ends[0], "x", 1, MSG_NOSIGNAL) >= 0);
  void *folder = plain_opendir("d");
  for (struct old_dirent *entry; (entry = plain_readdir(folder));)
    if (entry->d_name[0] != '.') printf("entry %s type %d\n", entry->d_name, entry->d_type);
  return 0;
}
