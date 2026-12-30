// Leases: what is granted and refused, and who is told when another open would break one.
// build: fork
// covers: o:F_GETLEASE
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include "say.h"
static volatile sig_atomic_t got, gfd, gsig;
static void onio(int s, siginfo_t *i, void *u) { got++; gsig = s; gfd = i->si_fd; }
int main(void) {
  close(open("f", O_CREAT | O_WRONLY | O_TRUNC, 0644));
  int fd = open("f", O_RDONLY);
  R("none", fcntl(fd, F_GETLEASE) == F_UNLCK); R("read lease", fcntl(fd, F_SETLEASE, F_RDLCK)); R("is read", fcntl(fd, F_GETLEASE) == F_RDLCK);
  R("write lease over read", fcntl(fd, F_SETLEASE, F_WRLCK)); R("is write", fcntl(fd, F_GETLEASE) == F_WRLCK);
  R("remove", fcntl(fd, F_SETLEASE, F_UNLCK)); R("none again", fcntl(fd, F_GETLEASE) == F_UNLCK); R("remove twice", fcntl(fd, F_SETLEASE, F_UNLCK));
  R("bad type", fcntl(fd, F_SETLEASE, 9)); R("closed", fcntl(99, F_GETLEASE)); R("closed set", fcntl(99, F_SETLEASE, F_RDLCK));
  { int o = open("f", O_RDWR); R("read lease while open for writing", fcntl(fd, F_SETLEASE, F_RDLCK)); R("write lease while opened twice", fcntl(fd, F_SETLEASE, F_WRLCK)); close(o); }
  { int w = open("f", O_RDWR); R("read lease on a writer", fcntl(w, F_SETLEASE, F_RDLCK)); close(w); }
  { int p[2]; pipe(p); R("lease on a pipe", fcntl(p[0], F_SETLEASE, F_RDLCK)); close(p[0]); close(p[1]); }
  { int d = open(".", O_RDONLY); R("lease on a folder", fcntl(d, F_SETLEASE, F_RDLCK)); close(d); }
  struct sigaction sa = {0}; sa.sa_sigaction = onio; sa.sa_flags = SA_SIGINFO; sigaction(SIGIO, &sa, 0); sigaction(SIGRTMIN, &sa, 0);
  // Another program's open for writing breaks a read lease: SIGIO to the holder.
  fcntl(fd, F_SETLEASE, F_RDLCK);
  { pid_t c = fork(); if (!c) { int o = open("f", O_WRONLY); _exit(o >= 0 ? 0 : 1); }
    for (int i = 0; i < 300 && !got; i++) usleep(10000);
    T("SIGIO came", got && gsig == SIGIO); R("during break", fcntl(fd, F_GETLEASE) == F_UNLCK); fcntl(fd, F_SETLEASE, F_UNLCK); int st; waitpid(c, &st, 0); R("opener", WEXITSTATUS(st)); }
  // With F_SETSIG the descriptor is named.
  fcntl(fd, F_SETSIG, SIGRTMIN); got = 0; fcntl(fd, F_SETLEASE, F_WRLCK);
  { pid_t c = fork(); if (!c) { int o = open("f", O_RDONLY); _exit(o >= 0 ? 0 : 1); }
    for (int i = 0; i < 300 && !got; i++) usleep(10000);
    T("own signal", got && gsig == SIGRTMIN); T("names the fd", gfd == fd); R("downgrade to", fcntl(fd, F_GETLEASE) == F_RDLCK); fcntl(fd, F_SETLEASE, F_RDLCK); int st; waitpid(c, &st, 0); R("opener", WEXITSTATUS(st)); }
  fcntl(fd, F_SETLEASE, F_UNLCK); got = 0; { int o = open("f", O_WRONLY); close(o); } usleep(100000); R("after removal, no signal", got);
  // Closing the descriptor ends the lease.
  fcntl(fd, F_SETLEASE, F_RDLCK); close(fd); fd = open("f", O_RDWR); R("gone with the close", fcntl(fd, F_GETLEASE) == F_UNLCK);
  return 0;
}
