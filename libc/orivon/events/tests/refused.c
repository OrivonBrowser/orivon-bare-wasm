// What an ordinary user is refused, and a lease a writer breaks.
// covers: f:fcntl
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <sys/fanotify.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int got;
static void handler(int s) { got = s; }

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  int r = fanotify_init(FAN_CLASS_CONTENT, O_RDONLY);
  printf("fanotify %d %d\n", r, errno == EPERM);
  signal(SIGIO, handler);
  close(open("leased", O_WRONLY | O_CREAT, 0644));
  int f = open("leased", O_RDONLY);
  r = fcntl(f, F_SETLEASE, F_RDLCK);
  printf("lease %d\n", r);
  int w = open("leased", O_WRONLY | O_NONBLOCK);
  for (int i = 0; i < 100 && !got; i++) usleep(2000);
  printf("writer signals %d now %d\n", got == SIGIO, fcntl(f, F_GETLEASE) == F_UNLCK);
  return 0;
}
