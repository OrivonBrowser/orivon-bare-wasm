// build: fork
// vfork() in a program with threads and with what starts threads behind its back (<aio.h>, a timer that runs a thread):
// its child, ended by a signal or not, leaves the parent's locks as they were, and no pthread_atfork handler runs.
// covers: f:aio_return f:getpid f:kill f:timer_create f:waitpid
#include <aio.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int handlers;
static void counted(void) { handlers++; }
static void expired(union sigval value) { (void)value; }
static void *idle(void *unused) { for (;;) pause(); return unused; }

static void reap(const char *what, pid_t child) {
  int status;
  if (waitpid(child, &status, 0) != child) printf("%s: no child\n", what);
  else if (WIFSIGNALED(status)) printf("%s: killed by %d\n", what, WTERMSIG(status));
  else printf("%s: exit %d\n", what, WEXITSTATUS(status));
}

static void round_of(const char *what) {
  for (int i = 0; i < 3; i++) {
    pid_t child = vfork();
    if (child == 0) {
      if (i < 2) kill(getpid(), SIGINT);
      _exit(3);
    }
    reap(what, child);
  }
  char text[8] = "";
  int fd = open("f", O_RDWR | O_CREAT | O_TRUNC, 0600);
  write(fd, "read", 4);
  struct aiocb request = {.aio_fildes = fd, .aio_buf = text, .aio_nbytes = 4};
  const struct aiocb *list[] = {&request};
  aio_read(&request);
  while (aio_error(&request)) aio_suspend(list, 1, 0);
  printf("%s: aio %d %s\n", what, (int)aio_return(&request), text);
  close(fd);
  FILE *file = fopen("f", "r");
  void *block = malloc(1 << 16);
  printf("%s: stdio %d, memory %d\n", what, file != 0, block != 0);
  fclose(file);
  free(block);
  pid_t child = fork();
  if (child == 0) _exit(4);
  reap(what, child);
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  pthread_atfork(counted, counted, 0);
  round_of("alone");
  printf("handlers %d\n", handlers);
  pthread_t thread;
  pthread_create(&thread, 0, idle, 0);
  timer_t timer;
  struct sigevent event = {.sigev_notify = SIGEV_THREAD, .sigev_notify_function = expired};
  printf("timer %d\n", timer_create(CLOCK_MONOTONIC, &event, &timer));
  round_of("threaded");
  printf("handlers %d\n", handlers);
  unlink("f");
  return 0;
}
