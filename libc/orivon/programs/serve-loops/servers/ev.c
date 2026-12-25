// An echo server on libev: a watcher per client, a timer, a signal, an async wake from a thread and a child watched.
#include <arpa/inet.h>
#include <ev.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static int accepted, open_now, peak, ticks, woken, child_status = -1;
static ev_async wake;

static void got(EV_P_ ev_io *w, int events) {
	char bytes[512]; ssize_t n = read(w->fd, bytes, sizeof bytes);
	if (n <= 0) { ev_io_stop(EV_A_ w); close(w->fd); free(w); open_now--; return; }
	if (n >= 5 && !memcmp(bytes, "quit\n", 5)) { ev_break(EV_A_ EVBREAK_ALL); return; }
	if (write(w->fd, bytes, n) != n) perror("write");
}
static void incoming(EV_P_ ev_io *w, int events) {
	int fd;
	while ((fd = accept(w->fd, 0, 0)) >= 0) {
		ev_io *client = malloc(sizeof *client);
		fcntl(fd, F_SETFL, O_NONBLOCK);
		ev_io_init(client, got, fd, EV_READ);
		ev_io_start(EV_A_ client);
		accepted++; if (++open_now > peak) peak = open_now;
	}
}
static void tick(EV_P_ ev_timer *w, int events) { ticks++; }
static void terminated(EV_P_ ev_signal *w, int events) { ev_break(EV_A_ EVBREAK_ALL); }
static void awake(EV_P_ ev_async *w, int events) { woken = 1; }
static void reaped(EV_P_ ev_child *w, int events) { child_status = WEXITSTATUS(w->rstatus); ev_child_stop(EV_A_ w); }
static void *wake_it(void *loop) { usleep(20000); ev_async_send(loop, &wake); return 0; }

int main(void) {
	struct sockaddr_in at = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	socklen_t length = sizeof at; int fd = socket(AF_INET, SOCK_STREAM, 0);
	struct ev_loop *loop = ev_default_loop(0);
	ev_io server; ev_timer timer; ev_signal term; ev_child child; pthread_t thread; pid_t pid;
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (bind(fd, (struct sockaddr *)&at, sizeof at) || listen(fd, 511) || getsockname(fd, (struct sockaddr *)&at, &length)) { perror("listen"); return 1; }
	fcntl(fd, F_SETFL, O_NONBLOCK);
	pid = fork();
	if (pid == 0) _exit(7);
	ev_child_init(&child, reaped, pid, 0); ev_child_start(loop, &child);
	ev_io_init(&server, incoming, fd, EV_READ); ev_io_start(loop, &server);
	ev_timer_init(&timer, tick, 0.01, 0.01); ev_timer_start(loop, &timer);
	ev_signal_init(&term, terminated, SIGTERM); ev_signal_start(loop, &term);
	ev_async_init(&wake, awake); ev_async_start(loop, &wake);
	pthread_create(&thread, 0, wake_it, loop);
	printf("listening %d\n", ntohs(at.sin_port));
	ev_run(loop, 0);
	pthread_join(thread, 0);
	printf("accepted %d peak %d timer %s async %d child %d\n", accepted, peak, ticks ? "ticked" : "silent", woken, child_status);
	printf("backend %s\n", ev_backend(loop) == EVBACKEND_EPOLL ? "epoll" : ev_backend(loop) == EVBACKEND_POLL ? "poll" : "select");
	return 0;
}
