// build: pic
// flags: -rdynamic
// What dlsym() gives for a name is the function a program's own call reaches, as ctypes and plugins ask for it: the one
// the headers name, where the headers send a call elsewhere.
#include <aio.h>
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <mqueue.h>
#include <poll.h>
#include <semaphore.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/inotify.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/timerfd.h>
#include <unistd.h>

typedef void (*function)(void);

static void check(const char *name, function called) {
  function found = (function)dlsym(RTLD_DEFAULT, name);
  if (found != called) printf("%s: %s\n", name, found ? "another function" : "not found");
}

int main(void) {
  check("accept4", (function)accept4);
  check("aio_fsync", (function)aio_fsync);
  check("dup3", (function)dup3);
  check("epoll_create1", (function)epoll_create1);
  check("epoll_ctl", (function)epoll_ctl);
  check("epoll_pwait", (function)epoll_pwait);
  check("epoll_wait", (function)epoll_wait);
  check("eventfd", (function)eventfd);
  check("fcntl", (function)fcntl);
  check("inotify_init1", (function)inotify_init1);
  check("mkostemp", (function)mkostemp);
  check("mkostemps", (function)mkostemps);
  check("mq_getattr", (function)mq_getattr);
  check("mq_open", (function)mq_open);
  check("mq_setattr", (function)mq_setattr);
  check("open", (function)open);
  check("openat", (function)openat);
  check("pipe2", (function)pipe2);
  check("poll", (function)poll);
  check("posix_openpt", (function)posix_openpt);
  check("posix_spawn_file_actions_addopen", (function)posix_spawn_file_actions_addopen);
  check("ppoll", (function)ppoll);
  check("pselect", (function)pselect);
  check("readdir", (function)readdir);
  check("sem_open", (function)sem_open);
  check("select", (function)select);
  check("shm_open", (function)shm_open);
  check("shutdown", (function)shutdown);
  check("signalfd", (function)signalfd);
  check("socket", (function)socket);
  check("socketpair", (function)socketpair);
  check("timerfd_create", (function)timerfd_create);
  check("syscall", (function)syscall);
  int (*opened)(const char *, int, ...) = (int (*)(const char *, int, ...))dlsym(RTLD_DEFAULT, "open");
  int fd = opened("f", O_WRONLY | O_CREAT | O_EXCL, 0600);
  printf("made %d\n", fd >= 0);
  printf("again %d\n", opened("f", O_WRONLY | O_CREAT | O_EXCL, 0600));
  int (*control)(int, int, ...) = (int (*)(int, int, ...))dlsym(RTLD_DEFAULT, "fcntl");
  printf("mode %d\n", (control(fd, F_GETFL) & O_ACCMODE) == O_WRONLY);
  unlink("f");
  printf("done\n");
  return 0;
}
