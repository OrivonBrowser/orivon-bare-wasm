// build: fork
// limit: 120
// fork() while another thread starts asynchronous reads on new descriptors, which takes the lock of the requests and
// then the allocator's: fork must take them in the same order.
// covers: f:waitpid
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define FORKS 300

static _Atomic int stop;

static void *reads(void *arg) {
  static char byte;
  for (int n = 0; !stop; n++) {
    int fd = open("/dev/zero", O_RDONLY);
    // A number never used before has no queue yet, which is made with the lock held for writing.
    int high = fcntl(fd, F_DUPFD, 10 + n % 900);
    close(fd);
    struct aiocb cb = {.aio_fildes = high, .aio_buf = &byte, .aio_nbytes = 1};
    const struct aiocb *list[] = {&cb};
    if (!aio_read(&cb)) {
      while (aio_error(&cb) == EINPROGRESS) aio_suspend(list, 1, 0);
      aio_return(&cb);
    }
    close(high);
  }
  return arg;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, reads, 0);
  int done = 0;
  for (; done < FORKS; done++) {
    pid_t pid = fork();
    if (pid == 0) _exit(0);
    int status;
    if (pid < 0 || waitpid(pid, &status, 0) != pid || status) break;
  }
  stop = 1;
  pthread_join(t, 0);
  printf("%d forks beside asynchronous reads\n", done);
  return 0;
}
