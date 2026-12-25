// An echo server on libuv. Each line is answered from the thread pool, a signal ends it, and "quit" ends it cleanly.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <uv.h>

static uv_loop_t *loop;
static uv_tcp_t server;
static uv_signal_t on_term;
static int accepted, open_now, peak, worked;

struct answer { uv_work_t work; uv_write_t write; uv_stream_t *to; char *bytes; size_t length; };

static void closed(uv_handle_t *handle) { open_now--; free(handle); }
static void stop_one(uv_handle_t *handle, void *arg) {
	if (uv_is_closing(handle)) return;
	uv_close(handle, handle->type == UV_TCP && handle != (uv_handle_t *)&server ? closed : NULL);
}
static void give(uv_loop_t *l, size_t n, uv_buf_t *buf) { buf->base = malloc(n); buf->len = n; }
static void sent(uv_write_t *w, int status) { struct answer *a = w->data; free(a->bytes); free(a); }
static void count(uv_work_t *w) { __atomic_add_fetch(&worked, 1, __ATOMIC_SEQ_CST); }
static void counted(uv_work_t *w, int status) {
	struct answer *a = w->data;
	uv_buf_t buf = uv_buf_init(a->bytes, a->length);
	if (status || uv_is_closing((uv_handle_t *)a->to)) { free(a->bytes); free(a); return; }
	a->write.data = a;
	uv_write(&a->write, a->to, &buf, 1, sent);
}
static void got(uv_stream_t *client, ssize_t n, const uv_buf_t *buf) {
	if (n < 0) { free(buf->base); uv_close((uv_handle_t *)client, closed); return; }
	if (n == 0) { free(buf->base); return; }
	if (n >= 5 && !memcmp(buf->base, "quit\n", 5)) { free(buf->base); uv_walk(loop, stop_one, NULL); return; }
	struct answer *a = malloc(sizeof *a);
	a->work.data = a; a->to = client; a->bytes = buf->base; a->length = n;
	uv_queue_work(loop, &a->work, count, counted);
}
static void incoming(uv_stream_t *s, int status) {
	if (status) { printf("listen: %s\n", uv_strerror(status)); return; }
	uv_tcp_t *client = malloc(sizeof *client);
	uv_tcp_init(loop, client);
	if (uv_accept(s, (uv_stream_t *)client)) { uv_close((uv_handle_t *)client, closed); return; }
	accepted++; if (++open_now > peak) peak = open_now;
	uv_read_start((uv_stream_t *)client, (uv_alloc_cb)give, got);
}
static void terminated(uv_signal_t *s, int num) { uv_walk(loop, stop_one, NULL); }

int main(void) {
	struct sockaddr_in at; struct sockaddr_storage name; int length = sizeof name, err;
	setvbuf(stdout, NULL, _IOLBF, 0);
	loop = uv_default_loop();
	uv_tcp_init(loop, &server);
	uv_ip4_addr("127.0.0.1", 0, &at);
	uv_tcp_bind(&server, (struct sockaddr *)&at, 0);
	if ((err = uv_listen((uv_stream_t *)&server, 511, incoming))) { printf("listen: %s\n", uv_strerror(err)); return 1; }
	uv_tcp_getsockname(&server, (struct sockaddr *)&name, &length);
	uv_signal_init(loop, &on_term);
	uv_signal_start(&on_term, terminated, SIGTERM);
	printf("listening %d\n", ntohs(((struct sockaddr_in *)&name)->sin_port));
	uv_run(loop, UV_RUN_DEFAULT);
	printf("accepted %d peak %d pooled %s\n", accepted, peak, worked >= 1000 ? "all" : "some");
	printf("closed %s\n", uv_loop_close(loop) ? "with handles left" : "clean");
	return 0;
}
