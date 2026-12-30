// What a program cannot reach here: the devices and the desktop, a fault on a bad pointer, machine code made while running,
// and more processes and threads than the family may hold.
// build: fork
// linux: no, a computer with these devices and a desktop answers otherwise
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <sys/un.h>
#include <unistd.h>
#include "say.h"

static volatile sig_atomic_t caught;
static void take(int n) { (void)n; caught = 1; }

static void device(const char *name, const char *path) {
  errno = 0;
  int fd = open(path, O_RDWR);
  printf("%s: %s\n", name, fd < 0 ? why(errno) : "open");
}

static void desktop(const char *name, const char *path) {
  int s = socket(AF_UNIX, SOCK_STREAM, 0);
  struct sockaddr_un at = { .sun_family = AF_UNIX };
  strcpy(at.sun_path, path);
  errno = 0;
  printf("%s: %s\n", name, connect(s, (void *)&at, sizeof at) ? why(errno) : "connected");
  close(s);
}

int main(void) {
  device("sound", "/dev/snd/controlC0");
  device("USB", "/dev/bus/usb/001/001");
  device("serial port", "/dev/ttyS0");
  device("graphics card", "/dev/dri/card0");
  desktop("X11", "/tmp/.X11-unix/X0");
  desktop("Wayland", "/run/user/1000/wayland-0");
  desktop("D-Bus", "/run/dbus/system_bus_socket");
  signal(SIGSEGV, take);
  volatile int *volatile bad = (int *)16;
  int value = *bad;
  printf("read of a bad pointer: went on, handler ran %d\n", caught);
  (void)value;
  fflush(stdout);
  if (fork() == 0) {
    // x86's `ret`, as a compiler that makes code would write it.
    unsigned char *code = mmap(0, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    code[0] = 0xc3;
    ((void (*)(void))code)();
    _exit(0);
  }
  int status = 0;
  wait(&status);
  printf("running code written to memory: ended by a signal %d\n", WIFSIGNALED(status));
  char most[16] = "";
  int fd = open("/proc/sys/kernel/threads-max", O_RDONLY);
  read(fd, most, sizeof most - 1);
  printf("threads at most %s\n", atoi(most) >= 300 && atoi(most) <= 512 ? "300 to 512" : most);
  return 0;
}
