/* The thread and clock functions that need no kernel here: a processor clock reads the time the program has
 * existed. */
#define _GNU_SOURCE
#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "pthread_impl.h"
#include "syscall.h"

/* Kept in bits the mutex does not read; a ceiling never given reads as SCHED_FIFO's lowest, as under glibc. */
int pthread_mutexattr_setprioceiling(pthread_mutexattr_t *a, int ceiling)
{
	if (ceiling < 1 || ceiling > 99) return EINVAL;
	a->__attr = (a->__attr & ~(127U << 12)) | (unsigned)ceiling << 12;
	return 0;
}

int pthread_mutexattr_getprioceiling(const pthread_mutexattr_t *restrict a, int *restrict ceiling)
{
	int kept = a->__attr >> 12 & 127;
	*ceiling = kept ? kept : 1;
	return 0;
}

int clock_getcpuclockid(pid_t pid, clockid_t *clock)
{
	if (pid < 0 || (pid && pid != getpid() && kill(pid, 0) && errno == ESRCH))
		return ESRCH;
	*clock = !pid || pid == getpid() ? CLOCK_PROCESS_CPUTIME_ID : (clockid_t)((-(unsigned)pid - 1) * 8 + 2);
	return 0;
}

int pthread_getcpuclockid(pthread_t t, clockid_t *clock)
{
	/* The thread's own clock, the calling thread's too: never CLOCK_THREAD_CPUTIME_ID, as on Linux. */
	*clock = (clockid_t)((-(unsigned)t->tid - 1) * 8 + 6);
	return 0;
}

static int queue_thread(pid_t pid, int tid, int sig, int code, const union sigval value)
{
	siginfo_t si;
	memset(&si, 0, sizeof si);
	si.si_signo = sig;
	si.si_code = code;
	si.si_value = value;
	si.si_pid = getpid();
	si.si_uid = getuid();
	return -__syscall(SYS_rt_tgsigqueueinfo, pid, tid, sig, &si);
}

int pthread_sigqueue(pthread_t t, int sig, const union sigval value)
{
	if (!t->tid) return ESRCH;
	if (sig - 32U < 3) return EINVAL;
	return queue_thread(getpid(), t->tid, sig, SI_QUEUE, value);
}

int tgkill(pid_t pid, pid_t tid, int sig)
{
	if (pid <= 0 || tid <= 0) { errno = EINVAL; return -1; }
	int error = queue_thread(pid, tid, sig, SI_TKILL, (union sigval){0});
	if (error) { errno = error; return -1; }
	return 0;
}
