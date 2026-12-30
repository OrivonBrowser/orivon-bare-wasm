// build: fork
// A shared mapping costs the program none of its low descriptor numbers, and a program it execs finds no file of it open.
// covers: f:fork f:write
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

int main(int argc, char **argv) {
  if (argc > 1) {
    int open_ones = 0;
    for (int fd = 3; fd < 1024; fd++) open_ones += fcntl(fd, F_GETFD) >= 0;
    printf("after exec %d\n", open_ones);
    return 0;
  }
  int fd = open("mapped", O_RDWR | O_CREAT | O_TRUNC, 0600);
  if (write(fd, "data", 4) != 4) return 1;
  char *map = mmap(0, 4096, PROT_READ, MAP_SHARED, fd, 0);
  close(fd);
  int first = open("mapped", O_RDONLY), second = open("mapped", O_RDONLY);
  printf("mapped %d, then %d %d\n", !memcmp(map, "data", 4), first, second);
  close(first);
  close(second);
  fflush(stdout);
  if (fork() == 0) {
    execl("/proc/self/exe", argv[0], "child", (char *)0);
    _exit(127);
  }
  int status;
  wait(&status);
  unlink("mapped");
  return status != 0;
}
