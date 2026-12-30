// covers: o:FIOASYNC
#include "common.h"
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <signal.h>
static volatile sig_atomic_t io;
static void h(int s) { io++; }
static void settle(void) { for (int i = 0; i < 20; i++) usleep(10000); }
static int since(void) { int n = io; io = 0; return n > 0; }
static void run(const char *n, int r, int w) {
  int on = 1, off = 0, me = getpid(); char b[65536];
  printf("%s: own %d\n", n, fcntl(r, F_SETOWN, me));
  R("async on", ioctl(r, FIOASYNC, &on)); printf("O_ASYNC %d\n", !!(fcntl(r, F_GETFL) & O_ASYNC));
  settle(); since(); write(w, "a", 1); settle(); printf("input: signal %d\n", since());
  read(r, b, 1); settle(); since(); write(w, "b", 1); settle(); printf("input again: signal %d\n", since());
  R("async off", ioctl(r, FIOASYNC, &off)); printf("O_ASYNC %d\n", !!(fcntl(r, F_GETFL) & O_ASYNC));
  settle(); since(); write(w, "c", 1); settle(); printf("off: signal %d\n", since());
  read(r, b, 2);
  // the writing end is told when there is room again
  fcntl(w, F_SETOWN, me); fcntl(w, F_SETFL, O_NONBLOCK); memset(b, 0, sizeof b); while (write(w, b, 4096) > 0) {}
  ioctl(w, FIOASYNC, &on); settle(); since(); fcntl(r, F_SETFL, O_NONBLOCK); while (read(r, b, sizeof b) > 0) {} settle(); int told = since(); if (n[0] == 'p') printf("room: signal %d\n", told);
}
int main(void) {
  signal(SIGIO, h);
  int p[2]; pipe(p); run("pipe", p[0], p[1]);
  int u[2]; socketpair(AF_UNIX, SOCK_STREAM, 0, u); run("socket", u[0], u[1]);
  int on = 1; R("async closed", ioctl(300, FIOASYNC, &on));
  return 0;
}
