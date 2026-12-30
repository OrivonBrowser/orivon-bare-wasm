// build: fork
// covers: f:epoll_ctl f:epoll_wait f:fstat f:mq_close f:mq_notify f:mq_open f:mq_receive f:mq_send f:mq_setattr f:mq_timedreceive f:mq_timedsend
// covers: f:mq_unlink
#include "common.h"
#include <mqueue.h>
#include <poll.h>
#include <sys/epoll.h>
#include <sys/stat.h>

static volatile sig_atomic_t notified, code, value;
static void on_notice(int sig, siginfo_t *info, void *ctx)
{
	(void)sig; (void)ctx;
	notified++;
	code = info->si_code;
	value = info->si_value.sival_int;
}

static volatile int called;
static void called_back(union sigval v) { called = v.sival_int; }

static void take(mqd_t q, const char *what)
{
	char buf[64] = "";
	unsigned prio = 0;
	ssize_t n = mq_receive(q, buf, sizeof buf, &prio);
	if (n < 0) say(what, n);
	else printf("%s: %zd prio %u %s\n", what, n, prio, buf);
}

static struct timespec soon(void)
{
	struct timespec at;
	clock_gettime(CLOCK_REALTIME, &at);
	at.tv_nsec += 30000000;
	if (at.tv_nsec >= 1000000000) at.tv_sec++, at.tv_nsec -= 1000000000;
	return at;
}

int main(void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	mq_unlink("/orivon-q");
	struct mq_attr small = {.mq_maxmsg = 3, .mq_msgsize = 32}, got;
	say("open absent", mq_open("/orivon-q", O_RDONLY));
	say("open bad name", mq_open("/a/b", O_RDWR | O_CREAT, 0600, (void *)0));
	say("open root", mq_open("/", O_RDWR | O_CREAT, 0600, (void *)0));
	struct mq_attr big = {.mq_maxmsg = 100, .mq_msgsize = 32};
	say("open too big", mq_open("/orivon-q", O_RDWR | O_CREAT, 0600, &big));
	mqd_t q = mq_open("/orivon-q", O_RDWR | O_CREAT | O_EXCL, 0600, &small);
	say("create", q >= 0);
	say("create again", mq_open("/orivon-q", O_RDWR | O_CREAT | O_EXCL, 0600, &small));
	say("cloexec", fcntl(q, F_GETFD) & FD_CLOEXEC);
	mq_getattr(q, &got);
	printf("flags %ld max %ld size %ld cur %ld\n", got.mq_flags, got.mq_maxmsg, got.mq_msgsize, got.mq_curmsgs);
	struct pollfd pf = {q, POLLIN | POLLOUT};
	poll(&pf, 1, 0);
	printf("empty poll in %d out %d\n", !!(pf.revents & POLLIN), !!(pf.revents & POLLOUT));
	say("send low", mq_send(q, "low", 4, 1));
	say("send high", mq_send(q, "high", 5, 9));
	say("send low2", mq_send(q, "low2", 5, 1));
	poll(&pf, 1, 0);
	printf("full poll in %d out %d\n", !!(pf.revents & POLLIN), !!(pf.revents & POLLOUT));
	struct timespec at = soon();
	say("full timed", mq_timedsend(q, "x", 1, 0, &at));
	at.tv_nsec = -1;
	say("bad time", mq_timedsend(q, "x", 1, 0, &at));
	say("bad priority", mq_send(q, "x", 1, 40000));
	char longer[40] = "";
	say("too long", mq_send(q, longer, 33, 0));
	say("short buffer", mq_receive(q, longer, 16, 0));
	struct stat st;
	say("fstat", fstat(q, &st));
	printf("regular %d size %ld\n", S_ISREG(st.st_mode), (long)st.st_size);
	take(q, "first");
	take(q, "second");
	take(q, "third");
	at = soon();
	say("empty timed", mq_timedreceive(q, longer, 40, 0, &at));
	struct mq_attr nonblock = {.mq_flags = O_NONBLOCK};
	say("set nonblock", mq_setattr(q, &nonblock, &got));
	printf("old flags %ld\n", got.mq_flags);
	take(q, "nonblock");
	mq_getattr(q, &got);
	printf("flags now %d\n", got.mq_flags == O_NONBLOCK);
	nonblock.mq_flags = 0;
	mq_setattr(q, &nonblock, 0);
	mqd_t reader = mq_open("/orivon-q", O_RDONLY);
	say("read only send", mq_send(reader, "x", 1, 0));
	say("not a queue", mq_send(0, "x", 1, 0));

	/* A child waits, and the parent wakes it. */
	pid_t p = fork();
	if (p == 0) {
		take(q, "child");
		_exit(0);
	}
	usleep(50000);
	mq_send(q, "wake", 5, 2);
	waitpid(p, 0, 0);

	/* A signal when a message reaches an empty queue, once. */
	struct sigaction sa = {.sa_sigaction = on_notice, .sa_flags = SA_SIGINFO};
	sigaction(SIGUSR1, &sa, 0);
	struct sigevent ev = {.sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGUSR1};
	ev.sigev_value.sival_int = 42;
	say("notify", mq_notify(q, &ev));
	say("notify busy", mq_notify(q, &ev));
	mq_send(q, "a", 2, 0);
	usleep(20000);
	printf("notified %d mesgq %d value %d\n", notified, code == SI_MESGQ, value);
	mq_send(q, "b", 2, 0);
	usleep(20000);
	printf("once %d\n", notified);
	say("notify again", mq_notify(q, &ev));
	mq_send(q, "c", 2, 0);
	usleep(20000);
	printf("not on a queue that was not empty %d\n", notified);
	take(q, "a");
	take(q, "b");
	take(q, "c");
	say("take back", mq_notify(q, 0));
	mq_send(q, "d", 2, 0);
	usleep(20000);
	printf("taken back %d\n", notified);
	take(q, "d");

	struct sigevent th = {.sigev_notify = SIGEV_THREAD};
	th.sigev_notify_function = called_back;
	th.sigev_value.sival_int = 7;
	say("notify thread", mq_notify(q, &th));
	mq_send(q, "t", 2, 0);
	for (int i = 0; i < 200 && !called; i++) usleep(5000);
	printf("called %d\n", called);
	take(q, "t");

	/* epoll wakes on a message. */
	int ep = epoll_create1(0);
	struct epoll_event e = {EPOLLIN}, out;
	say("epoll add", epoll_ctl(ep, EPOLL_CTL_ADD, q, &e));
	p = fork();
	if (p == 0) {
		usleep(50000);
		mq_send(q, "late", 5, 0);
		_exit(0);
	}
	say("epoll wait", epoll_wait(ep, &out, 1, 2000));
	waitpid(p, 0, 0);
	take(q, "late");

	catch_alarm();
	alarm(1);
	say("interrupted", mq_receive(q, longer, 40, 0));

	say("unlink", mq_unlink("/orivon-q"));
	say("unlink again", mq_unlink("/orivon-q"));
	say("open unlinked", mq_open("/orivon-q", O_RDONLY));
	mq_send(q, "still", 6, 0);
	take(reader, "still works");
	say("close", mq_close(q));
	say("close again", mq_close(q));
	say("send closed", mq_send(q, "x", 1, 0));
	return 0;
}
