/* POSIX timers. The host keeps them; SIGEV_THREAD is a thread here that waits for the timer's signal. */
#include "orivon_any.h"
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "pthread_impl.h"
#include "syscall.h"

struct ksigevent {
	union sigval value;
	int signo, notify, tid;
};

struct threaded {
	pthread_barrier_t ready;
	void (*notify)(union sigval);
	union sigval value;
	pthread_t thread;
	volatile int dead;
	int id;
};

/* A timer_t is the host's number, or with the top bit set the address of a thread timer, halved. */
#define IS_THREADED(t) ((int)(intptr_t)(t) < 0)
#define THREADED(t) ((struct threaded *)((uintptr_t)(t) << 1))
#define ID(t) (IS_THREADED(t) ? THREADED(t)->id : (int)(intptr_t)(t))

static void *run(void *arg)
{
	struct threaded *timer = arg;
	unsigned long long all = ~0ULL;
	unsigned long long mine = 1ULL << (SIGTIMER - 1);
	__syscall(SYS_rt_sigprocmask, SIG_SETMASK, &all, 0, _NSIG/8);
	pthread_barrier_wait(&timer->ready);
	while (!timer->dead) {
		siginfo_t si;
		long sig = __syscall(SYS_rt_sigtimedwait, &mine, &si, 0, _NSIG/8);
		if (!timer->dead && sig == SIGTIMER && si.si_code == SI_TIMER)
			ORIVON_CALL("vp", timer->notify, ((long long[]){ORIVON_WORD(timer->value.sival_ptr)}), timer->value);
	}
	free(timer);
	return 0;
}

/* The thread sees it is dead once a signal ends its wait; it frees the timer. */
static void stop(struct threaded *timer)
{
	int tid = timer->thread->tid;
	siginfo_t si = { .si_signo = SIGTIMER, .si_code = SI_QUEUE };
	timer->dead = 1;
	__syscall(SYS_rt_tgsigqueueinfo, getpid(), tid, SIGTIMER, &si);
}

void __orivon_timers(void);

int timer_create(clockid_t clock, struct sigevent *restrict evp, timer_t *restrict res)
{
	struct ksigevent ev = { .signo = SIGALRM, .notify = SIGEV_SIGNAL };
	struct threaded *timer = 0;
	int id;
	long r;
	__orivon_timers();
	if (evp && evp->sigev_notify == SIGEV_THREAD) {
		pthread_attr_t attr;
		int error;
		timer = calloc(1, sizeof *timer);
		if (!timer) return -1;
		timer->notify = evp->sigev_notify_function;
		timer->value = evp->sigev_value;
		if (evp->sigev_notify_attributes) attr = *evp->sigev_notify_attributes;
		else pthread_attr_init(&attr);
		pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
		pthread_barrier_init(&timer->ready, 0, 2);
		error = pthread_create(&timer->thread, &attr, run, timer);
		if (error) {
			free(timer);
			errno = error;
			return -1;
		}
		pthread_barrier_wait(&timer->ready);
		ev.signo = SIGTIMER;
		ev.notify = SIGEV_THREAD_ID;
		ev.tid = timer->thread->tid;
	} else if (evp) {
		ev.value = evp->sigev_value;
		ev.signo = evp->sigev_signo;
		ev.notify = evp->sigev_notify;
		if (ev.notify == SIGEV_THREAD_ID) ev.tid = evp->sigev_notify_thread_id;
	}
	/* A handler for the timer's signal is run by the host's delivery, so the host must be told of it. */
	r = __syscall(SYS_timer_create, clock, evp ? &ev : 0, &id);
	if (r < 0) {
		if (timer) {
			stop(timer);
		}
		errno = -r;
		return -1;
	}
	if (timer) {
		timer->id = id;
		*res = (timer_t)(INT_MIN | (uintptr_t)timer >> 1);
	} else {
		*res = (timer_t)(intptr_t)id;
	}
	return 0;
}

int timer_delete(timer_t t)
{
	long r = __syscall(SYS_timer_delete, ID(t));
	if (IS_THREADED(t) && !r) {
		struct threaded *timer = THREADED(t);
		stop(THREADED(t));
	}
	return __syscall_ret(r);
}

int timer_gettime(timer_t t, struct itimerspec *value)
{
	return syscall(SYS_timer_gettime, ID(t), value);
}

int timer_settime(timer_t t, int flags, const struct itimerspec *restrict value, struct itimerspec *restrict old)
{
	return syscall(SYS_timer_settime, ID(t), flags, value, old);
}

int timer_getoverrun(timer_t t)
{
	return syscall(SYS_timer_getoverrun, ID(t));
}
