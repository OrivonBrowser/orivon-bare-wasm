// An HTTP server on libevent's evhttp, with a timer and a signal event beside it.
#include <arpa/inet.h>
#include <event2/buffer.h>
#include <event2/event.h>
#include <event2/http.h>
#include <event2/thread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

static struct event_base *base;
static int answered, ticks;

static void answer(struct evhttp_request *request, void *arg) {
	const char *path = evhttp_request_get_uri(request);
	struct evbuffer *body = evbuffer_new();
	evbuffer_add_printf(body, "path=%s\n", path);
	evhttp_send_reply(request, 200, "OK", body);
	evbuffer_free(body);
	answered++;
	if (!strcmp(path, "/quit")) event_base_loopexit(base, 0);
}
static void tick(evutil_socket_t fd, short what, void *arg) { ticks++; }
static void terminated(evutil_socket_t fd, short what, void *arg) { event_base_loopbreak(base); }

int main(void) {
	struct sockaddr_in name; socklen_t length = sizeof name;
	struct timeval period = { 0, 10000 };
	setvbuf(stdout, NULL, _IOLBF, 0);
	evthread_use_pthreads();
	base = event_base_new();
	struct evhttp *http = evhttp_new(base);
	evhttp_set_gencb(http, answer, 0);
	struct evhttp_bound_socket *bound = evhttp_bind_socket_with_handle(http, "127.0.0.1", 0);
	if (!bound || getsockname(evhttp_bound_socket_get_fd(bound), (struct sockaddr *)&name, &length)) { perror("listen"); return 1; }
	struct event *timer = event_new(base, -1, EV_PERSIST, tick, 0), *term = evsignal_new(base, SIGTERM, terminated, 0);
	event_add(timer, &period);
	event_add(term, 0);
	printf("listening %d\n", ntohs(name.sin_port));
	event_base_dispatch(base);
	printf("answered %d timer %s backend %s\n", answered, ticks ? "ticked" : "silent", event_base_get_method(base));
	event_free(timer); event_free(term); evhttp_free(http); event_base_free(base);
	return 0;
}
