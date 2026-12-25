#include "orivon_any.h"
#include <errno.h>
#include <mqueue.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include "syscall.h"

/* A thread notification has no netlink socket to hear from: the host keeps the registration and a thread waits for it. */
#define ORIVON_MQ_WAIT 0x4f28

struct waiting {
	long ticket;
	void (*call)(union sigval);
	union sigval value;
};

static void *await_notice(void *p)
{
	struct waiting w = *(struct waiting *)p;
	long r;
	free(p);
	do r = __syscall(ORIVON_MQ_WAIT, w.ticket);
	while (r == -EINTR);
	if (r == 1) ORIVON_CALL("vp", w.call, ((long long[]){ORIVON_WORD(w.value.sival_ptr)}), w.value);
	return 0;
}

int mq_notify(mqd_t mqd, const struct sigevent *sev)
{
	pthread_attr_t attr;
	pthread_t thread;
	struct waiting *w;
	long ticket;

	if (!sev || sev->sigev_notify != SIGEV_THREAD)
		return syscall(SYS_mq_notify, mqd, sev);

	w = malloc(sizeof *w);
	if (!w) return -1;
	ticket = syscall(SYS_mq_notify, mqd, sev);
	if (ticket < 0) {
		free(w);
		return -1;
	}
	w->ticket = ticket;
	w->call = sev->sigev_notify_function;
	w->value = sev->sigev_value;

	if (sev->sigev_notify_attributes) attr = *sev->sigev_notify_attributes;
	else pthread_attr_init(&attr);
	pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
	if (pthread_create(&thread, &attr, await_notice, w)) {
		__syscall(SYS_mq_notify, mqd, 0);
		free(w);
		errno = EAGAIN;
		return -1;
	}
	return 0;
}
