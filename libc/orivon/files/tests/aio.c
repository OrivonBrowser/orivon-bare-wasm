// The asynchronous reads and writes of <aio.h>, and what a list of them tells.
// covers: f:aio_error f:aio_read f:aio_return f:aio_write f:lio_listio
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static volatile int each, all;
static void one (int s) { each++; }
static void last (int s) { all = each + 100; }

static struct aiocb request (int fd, int op, char *buf, int signo)
{
  struct aiocb cb;
  memset (&cb, 0, sizeof cb);
  cb.aio_fildes = fd;
  cb.aio_buf = buf;
  cb.aio_nbytes = 16;
  cb.aio_lio_opcode = op;
  cb.aio_sigevent.sigev_notify = signo ? SIGEV_SIGNAL : SIGEV_NONE;
  cb.aio_sigevent.sigev_signo = signo;
  return cb;
}

static int finish (struct aiocb *cb)
{
  const struct aiocb *list[1] = { cb };
  while (aio_error (cb) == EINPROGRESS) aio_suspend (list, 1, NULL);
  return aio_error (cb);
}

static void show (const char *name, int taken, struct aiocb *cb)
{
  int error = finish (cb);
  printf ("%s %d %d %zd\n", name, taken, error == EBADF ? -9 : error, aio_return (cb));
}

int main (void)
{
  char buf[16] = "0123456789abcde", back[16] = { 0 };
  int fd = open ("aio.tmp", O_CREAT | O_TRUNC | O_RDWR, 0600);
  struct aiocb w = request (fd, LIO_WRITE, buf, 0), r = request (fd, LIO_READ, back, 0);
  show ("write", aio_write (&w), &w);
  show ("read", aio_read (&r), &r);
  printf ("read back %s\n", back);

  struct aiocb bad = request (-1, LIO_READ, back, 0);
  show ("closed descriptor", aio_read (&bad), &bad);
  struct aiocb sync = request (-1, LIO_READ, back, 0);
  errno = 0;
  int refused = aio_fsync (O_SYNC, &sync);
  printf ("sync a closed descriptor %d %d\n", refused, errno == EBADF);
  struct aiocb low = request (fd, LIO_READ, back, 0);
  low.aio_reqprio = -1;
  int rc = aio_read (&low);
  printf ("negative priority %d %d\n", rc, rc ? errno == EINVAL : 0);

  struct aiocb a = request (fd, -1, buf, 0), n = request (fd, LIO_NOP, buf, 0), *list[2] = { &a, &n };
  errno = 0; rc = lio_listio (LIO_WAIT, list, 2, NULL);
  printf ("unknown operation %d %d %d\n", rc, errno == EIO, aio_error (&a) == EINVAL);
  errno = 0; rc = lio_listio (7, list, 2, NULL);
  printf ("unknown mode %d %d\n", rc, errno == EINVAL);

  sigset_t block, none;
  sigemptyset (&none); sigemptyset (&block); sigaddset (&block, SIGRTMIN); sigaddset (&block, SIGRTMIN + 1);
  sigprocmask (SIG_BLOCK, &block, NULL);
  struct sigaction act = { .sa_handler = one };
  act.sa_mask = block;
  sigaction (SIGRTMIN, &act, NULL);
  act.sa_handler = last;
  sigaction (SIGRTMIN + 1, &act, NULL);
  struct sigevent ev = { .sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGRTMIN + 1 };
  struct aiocb c[4], *many[4];
  for (int i = 0; i < 4; i++) {
    c[i] = request (i == 2 ? -1 : fd, i % 2 ? LIO_READ : LIO_WRITE, i % 2 ? back : buf, SIGRTMIN);
    many[i] = &c[i];
  }
  printf ("list %d\n", lio_listio (LIO_NOWAIT, many, 4, &ev));
  while (!all) sigsuspend (&none);
  printf ("requests told %d, before the list %d\n", each, all - 100);
  unlink ("aio.tmp");
  return 0;
}
