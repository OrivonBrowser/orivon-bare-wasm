// build: fork
// limit: 60
// Flags and commands written as the numbers Linux gives them: tested as numbers, as bits, and passed as literals.
// covers: f:aio_fsync f:dup3 f:eventfd f:fcntl f:mq_receive f:open f:pipe2 f:read f:sem_open f:syscall f:waitpid f:write
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <semaphore.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/timerfd.h>
#include <sys/wait.h>
#include <unistd.h>

static void say(const char *what, long result) { printf("%s: %ld %s\n", what, result < 0 ? -1L : result, result < 0 ? strerror(errno) : ""); }

static void ways(const char *what, int fd) {
  char c = 0;
  if (fd < 0) {
    printf("%s: open %s\n", what, strerror(errno));
    return;
  }
  int flags = fcntl(fd, 3);
  int reads = read(fd, &c, 1) >= 0, writes = write(fd, "x", 1) == 1;
  printf("%s: &3=%d rw-bit=%d wr-or-rw=%d append=%d nonblock=%d reads=%d writes=%d\n", what, flags & 3, !!(flags & 2), !!(flags & (1 | 2)),
         !!(flags & 1024), !!(flags & 2048), reads, writes);
  close(fd);
}

int main(int argc, char **argv) {
  if (argc > 1) return write(1, "spawned\n", 8) != 8;
  printf("numbers %d %d %d %d %d %d %d %d %d\n", O_RDONLY, O_WRONLY, O_RDWR, O_CREAT, O_EXCL, O_TRUNC, O_APPEND, O_NONBLOCK, O_CLOEXEC);
  printf("commands %d %d %d\n", F_DUPFD, F_GETFD, F_GETFL);
  ways("made", open("f", 1 | 64 | 512, 0644));
  ways("0", open("f", 0));
  ways("1", open("f", 1));
  ways("2", open("f", 2));
  ways("2 append", open("f", 2 | 1024 | 2048));
  say("excl", open("f", 1 | 64 | 128, 0600));
  say("directory", open("f", 65536));
  int dir = open(".", 65536 | 524288);
  say("folder cloexec", fcntl(dir, 1));
  ways("openat", openat(dir, "f", 2));
  close(dir);

  struct stat status;
  int fd = open("g", 01 | 0100, 0600);
  fstat(fd, &status);
  printf("mode %o size %d\n", status.st_mode & 0777, (int)status.st_size);
  write(fd, "abc", 3);
  close(fd);
  close(open("g", 01 | 01000));
  stat("g", &status);
  printf("truncated %d\n", (int)status.st_size);

  fd = open("f", 2);
  say("setfl", fcntl(fd, 4, 1024 | 2048));
  printf("after setfl %d %d %d\n", fcntl(fd, 3) & 3, !!(fcntl(fd, 3) & 1024), !!(fcntl(fd, 3) & 2048));
  int high = fcntl(fd, 0, 40);
  say("dupfd", high);
  say("dupfd cloexec", fcntl(fd, 1030, 50));
  say("its flag", fcntl(50, 1));
  struct flock lock = { .l_type = 1, .l_whence = SEEK_SET };
  say("setlk", fcntl(fd, 6, &lock));
  say("getlk", fcntl(fd, 5, &lock));
  say("lock type", lock.l_type);
  say("dup3", dup3(fd, 60, 524288));
  say("dup3 flag", fcntl(60, 1));
  say("dup3 bad", dup3(fd, 61, 1));
  close(fd);

  int ends[2];
  say("pipe2", pipe2(ends, 2048 | 524288));
  printf("pipe flags %d %d %d\n", fcntl(ends[0], 3) & 3, fcntl(ends[1], 3) & 3, !!(fcntl(ends[1], 3) & 2048));
  char c;
  say("empty read", read(ends[0], &c, 1));
  say("pipe2 bad", pipe2(ends, 64));

  int counter = eventfd(0, 2048 | 524288);
  long long value;
  say("eventfd", read(counter, &value, 8));
  say("eventfd cloexec", fcntl(counter, 1));
  say("eventfd bad", eventfd(0, 64));
  int ep = epoll_create1(524288);
  say("epoll cloexec", fcntl(ep, 1));
  int timer = timerfd_create(1, 2048);
  say("timer", read(timer, &value, 8));

  fd = syscall(SYS_openat, -100 == AT_FDCWD ? -100 : AT_FDCWD, "f", 2, 0);
  ways("syscall openat", fd);
  say("syscall pipe2", syscall(SYS_pipe2, ends, 2048));
  say("syscall fcntl", syscall(SYS_fcntl, ends[0], 3) & 2048);
  say("syscall getpid", syscall(SYS_getpid) > 0);
  fd = syscall(SYS_eventfd2, 0, 2048);
  say("syscall eventfd", read(fd, &value, 8));

  char name[] = "tmpXXXXXX";
  fd = mkostemp(name, 1024 | 524288);
  printf("mkostemp %d %d %d\n", fcntl(fd, 3) & 3, !!(fcntl(fd, 3) & 1024), fcntl(fd, 1));
  unlink(name);

  int shared = shm_open("/literals", 2 | 64 | 128, 0600);
  say("shm", shared < 0 ? -1 : fcntl(shared, 3) & 3);
  shm_unlink("/literals");
  sem_t *one = sem_open("/literals", 64 | 128, 0600, 1);
  say("sem", one == SEM_FAILED ? -1 : 0);
  say("sem again", sem_open("/literals", 64 | 128, 0600, 1) == SEM_FAILED ? -1 : 0);
  sem_unlink("/literals");

  struct mq_attr attributes = { .mq_maxmsg = 2, .mq_msgsize = 16 }, got;
  mq_unlink("/literals");
  mqd_t queue = mq_open("/literals", 2 | 64 | 2048, 0600, &attributes);
  say("mq", queue == (mqd_t)-1 ? -1 : 0);
  mq_getattr(queue, &got);
  printf("mq flags %ld\n", (long)got.mq_flags);
  char message[16];
  say("mq empty", mq_receive(queue, message, sizeof message, 0));
  got.mq_flags = 0;
  mq_setattr(queue, &got, &attributes);
  mq_getattr(queue, &got);
  printf("mq flags %ld then %ld\n", (long)attributes.mq_flags, (long)got.mq_flags);
  mq_unlink("/literals");

  struct aiocb request = { .aio_fildes = open("f", 2) };
  say("aio_fsync", aio_fsync(1052672, &request));
  say("aio_fsync bad", aio_fsync(2, &request));

  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_addopen(&actions, 1, "said", 1 | 64 | 512, 0600);
  char *args[] = { argv[0], "child", 0 };
  pid_t child;
  extern char **environ;
  int error = posix_spawn(&child, "/proc/self/exe", &actions, 0, args, environ), end = 0;
  if (!error) waitpid(child, &end, 0);
  char said[32] = { 0 };
  fd = open("said", 0);
  read(fd, said, sizeof said - 1);
  printf("spawn %d %d %s", error, end, said);
  unlink("said");
  unlink("f");
  unlink("g");
  return 0;
}
