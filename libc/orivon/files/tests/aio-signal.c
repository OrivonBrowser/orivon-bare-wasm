// What aio and lio_listio tell by a real-time signal carries the value the program gave, and a pipe looks like one.
// covers: f:aio_return
#include <aio.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static void take(const sigset_t *set, const char *what) {
  siginfo_t info;
  struct timespec most = {5, 0};
  int got = sigtimedwait(set, &info, &most);
  printf("%s: %d value %d asyncio %d\n", what, got == SIGRTMIN, got < 0 ? -1 : info.si_value.sival_int, got >= 0 && info.si_code == SI_ASYNCIO);
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  sigset_t set;
  sigemptyset(&set);
  sigaddset(&set, SIGRTMIN);
  sigprocmask(SIG_BLOCK, &set, 0);

  int fd = open("aio-signal.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  struct aiocb one = {.aio_fildes = fd, .aio_buf = "hello", .aio_nbytes = 5};
  one.aio_sigevent = (struct sigevent){.sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGRTMIN, .sigev_value.sival_int = 41};
  aio_write(&one);
  take(&set, "write");
  printf("wrote %zd\n", aio_return(&one));

  struct aiocb two = {.aio_fildes = fd, .aio_buf = "world", .aio_nbytes = 5, .aio_offset = 5, .aio_lio_opcode = LIO_WRITE};
  struct aiocb *list[] = {&two};
  struct sigevent done = {.sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGRTMIN, .sigev_value.sival_int = 42};
  lio_listio(LIO_NOWAIT, list, 1, &done);
  take(&set, "list");

  int ends[2];
  struct stat st;
  pipe(ends);
  fstat(ends[0], &st);
  printf("pipe is a fifo %d\n", S_ISFIFO(st.st_mode) != 0);
  unlink("aio-signal.tmp");
  return 0;
}
