// covers: f:truncate f:ftruncate f:lseek
// The names with 64 that _GNU_SOURCE gives are there, truncate64 too.
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void) {
  struct stat st;
  int fd = open("f", O_CREAT | O_TRUNC | O_RDWR, 0644);
  printf("write %zd\n", write(fd, "0123456789", 10));
  printf("truncate64 %d\n", truncate64("f", 4));
  stat("f", &st);
  printf("size %lld\n", (long long)st.st_size);
  printf("ftruncate64 %d\n", ftruncate64(fd, 7));
  printf("lseek64 %lld\n", (long long)lseek64(fd, 0, SEEK_END));
  printf("missing %d\n", truncate64("nothing", 0));
  return 0;
}
