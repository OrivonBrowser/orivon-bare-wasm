// pidfds, as glibc declares them.
#ifndef _SYS_PIDFD_H
#define _SYS_PIDFD_H
#include <fcntl.h>
#include <signal.h>
#include <bits/gnu/signal-posix.h>
#include <sys/wait.h>
#include <sys/types.h>

#define PIDFD_NONBLOCK O_NONBLOCK

int pidfd_open(pid_t pid, unsigned int flags);
int pidfd_getfd(int pidfd, int targetfd, unsigned int flags);
int pidfd_send_signal(int pidfd, int sig, siginfo_t *info, unsigned int flags);
#endif
