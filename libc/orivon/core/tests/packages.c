// What the native add-ons of real packages ask of a system, one line each.
// covers: f:bind f:connect f:fstat f:getpeername f:getpid f:getppid f:getpriority f:getsockopt f:getuid f:inet_ntoa f:inotify_add_watch f:isatty
// covers: f:listen f:read f:send
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

static const char *name_of(int error) {
  switch (error) {
    case 0: return "ok";
    case EISCONN: return "EISCONN";
    case ENOTSOCK: return "ENOTSOCK";
    case ENOTCONN: return "ENOTCONN";
    case ENOENT: return "ENOENT";
    case ECONNRESET: return "ECONNRESET";
    case EPIPE: return "EPIPE";
    default: return strerror(error);
  }
}
#define ERROR(call) (errno = 0, (void)(call), name_of(errno))

static long long clock_ns(clockid_t id) {
  struct timespec t = {0};
  clock_gettime(id, &t);
  return t.tv_sec * 1000000000LL + t.tv_nsec;
}

static void processes(void) {
  struct sysinfo info = {0};
  printf("getppid is a process: %d\n", getppid() > 0);
  int asked = sysinfo(&info);
  printf("sysinfo %d, memory %d, free %d, uptime %d\n", asked, info.totalram > 0, info.freeram > 0 && info.freeram <= info.totalram, info.uptime > 0);
  printf("CLOCK_BOOTTIME runs: %d\n", clock_ns(CLOCK_BOOTTIME) > 0);
  // The lowest: nobody may be refused it, however low the test itself was started.
  setpriority(PRIO_PROCESS, 0, 19);
  errno = 0;
  printf("priority kept: %d\n", getpriority(PRIO_PROCESS, 0));
  long long before = clock_ns(CLOCK_THREAD_CPUTIME_ID);
  for (volatile int i = 0; i < 20000000; i++) {}
  printf("a thread's processor time grows: %d\n", clock_ns(CLOCK_THREAD_CPUTIME_ID) > before);
  struct rusage use;
  printf("RUSAGE_THREAD: %s\n", ERROR(getrusage(RUSAGE_THREAD, &use)));
}

static void files(void) {
  struct stat st;
  int fd = open("some-file", O_CREAT | O_RDWR, 0640);
  fstat(fd, &st);
  printf("mode %o, block size over 0: %d, links %d\n", st.st_mode & 07777, st.st_blksize > 0, (int)st.st_nlink);
  close(fd);
  int watch = inotify_init1(IN_CLOEXEC);
  printf("watch what is not there: %s\n", ERROR(inotify_add_watch(watch, "not-there", IN_ALL_EVENTS)));
  printf("output is a terminal: %d, is a pipe or file: %d\n", isatty(1), fstat(1, &st) == 0 && (S_ISFIFO(st.st_mode) || S_ISREG(st.st_mode)));
}

static void sockets(void) {
  struct sockaddr_in here = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)}, got;
  socklen_t length = sizeof here;
  int one = socket(AF_INET, SOCK_DGRAM, 0), other = socket(AF_INET, SOCK_DGRAM, 0);
  bind(one, (struct sockaddr *)&here, sizeof here);
  getsockname(one, (struct sockaddr *)&here, &length);
  connect(other, (struct sockaddr *)&here, sizeof here);
  length = sizeof got;
  getsockname(other, (struct sockaddr *)&got, &length);
  printf("a connected datagram socket is at %s, port %d\n", inet_ntoa(got.sin_addr), got.sin_port != 0);

  int listener = socket(AF_INET, SOCK_STREAM, 0), client = socket(AF_INET, SOCK_STREAM, 0);
  here.sin_port = 0;
  bind(listener, (struct sockaddr *)&here, sizeof here);
  listen(listener, 5);
  length = sizeof here;
  getsockname(listener, (struct sockaddr *)&here, &length);
  printf("connect: %s\n", ERROR(connect(client, (struct sockaddr *)&here, sizeof here)));
  printf("connect again: %s\n", ERROR(connect(client, (struct sockaddr *)&here, sizeof here)));
  int served = accept(listener, NULL, NULL);
  struct linger now = {1, 0};
  setsockopt(served, SOL_SOCKET, SO_LINGER, &now, sizeof now);
  close(served);
  char byte;
  usleep(100000);
  printf("read after a reset: %s\n", ERROR(read(client, &byte, 1)));
  printf("send after it: %s\n", ERROR(send(client, "x", 1, MSG_NOSIGNAL)));
  length = sizeof got;
  printf("its peer: %s\n", ERROR(getpeername(client, (struct sockaddr *)&got, &length)));

  // The error is told once, to whoever asks first.
  int again = socket(AF_INET, SOCK_STREAM, 0), error = 0;
  connect(again, (struct sockaddr *)&here, sizeof here);
  served = accept(listener, NULL, NULL);
  setsockopt(served, SOL_SOCKET, SO_LINGER, &now, sizeof now);
  close(served);
  usleep(100000);
  length = sizeof error;
  getsockopt(again, SOL_SOCKET, SO_ERROR, &error, &length);
  printf("SO_ERROR after a reset: %s", name_of(error));
  getsockopt(again, SOL_SOCKET, SO_ERROR, &error, &length);
  printf(", then %s", name_of(error));
  int ended = read(again, &byte, 1);
  printf(", then read gives %d\n", ended);

  struct sockaddr_un path = {.sun_family = AF_UNIX, .sun_path = "a-socket"};
  int server = socket(AF_UNIX, SOCK_STREAM, 0), local = socket(AF_UNIX, SOCK_STREAM, 0);
  printf("unix bind: %s", ERROR(bind(server, (struct sockaddr *)&path, sizeof path)));
  printf(", listen: %s", ERROR(listen(server, 5)));
  printf(", connect: %s", ERROR(connect(local, (struct sockaddr *)&path, sizeof path)));
  printf(", again: %s\n", ERROR(connect(local, (struct sockaddr *)&path, sizeof path)));
  struct ucred who;
  int ends[2];
  pipe(ends);
  length = sizeof who;
  printf("credentials of a pipe: %s", ERROR(getsockopt(ends[0], SOL_SOCKET, SO_PEERCRED, &who, &length)));
  length = sizeof who;
  const char *asked = ERROR(getsockopt(local, SOL_SOCKET, SO_PEERCRED, &who, &length));
  printf(", of a socket: %s, pid %d, uid %d\n", asked, who.pid == getpid(), who.uid == getuid());
}

int main(void) {
  processes();
  files();
  sockets();
  return 0;
}
