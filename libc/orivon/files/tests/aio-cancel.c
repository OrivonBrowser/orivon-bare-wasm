// Cancelling requests that wait for room, and closing their descriptor, comes back.
// covers: f:aio_error
#include <aio.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static char data[1 << 16];
static struct aiocb request[6];

int main (void)
{
  int ends[2];
  for (int round = 0; round < 2; round++) {
    socketpair (AF_UNIX, SOCK_STREAM, 0, ends);
    for (int i = 0; i < 6; i++) {
      memset (&request[i], 0, sizeof request[i]);
      request[i].aio_fildes = ends[0];
      request[i].aio_buf = data;
      request[i].aio_nbytes = sizeof data;
      for (int tries = 0; aio_write (&request[i]) && tries < 100; tries++) usleep (1000);
    }
    usleep (100000);
    int running = 0;
    for (int i = 0; i < 6; i++) running += aio_error (&request[i]) == EINPROGRESS;
    printf ("waiting %d\n", running > 1);
    if (!round) {
      int r = aio_cancel (ends[0], &request[5]);
      printf ("the last one cancelled %d %d\n", r == AIO_CANCELED, aio_error (&request[5]) == ECANCELED);
    }
    static char sink[1 << 16];
    /* Room for what glibc goes on writing, for it does not cancel a write under way. */
    int r = aio_cancel (ends[0], NULL);
    for (int left = 1; left; ) {
      while (recv (ends[1], sink, sizeof sink, MSG_DONTWAIT) > 0);
      left = 0;
      for (int i = 0; i < 6; i++) left += aio_error (&request[i]) == EINPROGRESS;
      usleep (1000);
    }
    printf ("all ended, cancel answered %d\n", r != -1);
    close (ends[0]);
    close (ends[1]);
  }
  return 0;
}
