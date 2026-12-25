// pidfds, as glibc's <sys/pidfd.h> declares them: functions of the library, so that a configure script finds them. Weak, so
// that a program which brings its own of one of them still links.
#include <sys/pidfd.h>
#include <sys/syscall.h>
#include <unistd.h>

__attribute__((__weak__)) int pidfd_open(pid_t pid, unsigned int flags) {
	return (int)syscall(SYS_pidfd_open, pid, flags);
}
__attribute__((__weak__)) int pidfd_getfd(int pidfd, int targetfd, unsigned int flags) {
	return (int)syscall(SYS_pidfd_getfd, pidfd, targetfd, flags);
}
__attribute__((__weak__)) int pidfd_send_signal(int pidfd, int sig, siginfo_t *info, unsigned int flags) {
	return (int)syscall(SYS_pidfd_send_signal, pidfd, sig, info, flags);
}
