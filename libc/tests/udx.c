// udx: two UDX streams over two UDP sockets of one program move 200,000 bytes. libudx sets an IP TTL on every socket it binds.
#include <stdlib.h>
#include <string.h>
#include <udx.h>
#include <unistd.h>
#include "check.h"

#define SENT (200 * 1000)

static uv_loop_t loop;
static udx_t udx;
static udx_socket_t asock, bsock;
static udx_stream_t astream, bstream;
static char out[SENT], in[SENT];
static size_t got;
static int ended, closed;

static void on_close(udx_stream_t *stream, int status) {
  CHECK(status == 0, "stream closed without an error");
  if (++closed == 2) {
    udx_socket_close(&asock);
    udx_socket_close(&bsock);
  }
}

static void on_read(udx_stream_t *stream, ssize_t length, const uv_buf_t *buf) {
  if (length == UV_EOF) {
    ended = 1;
    return;
  }
  if (length < 0 || got + length > SENT) {
    CHECK(0, "a read is inside what was sent");
    return;
  }
  memcpy(in + got, buf->base, length);
  got += length;
}

static void bind_any_port(udx_socket_t *socket, struct sockaddr_in *address) {
  int length = sizeof(*address);
  CHECK(udx_socket_init(&udx, socket, NULL) == 0, "udx_socket_init");
  CHECK(uv_ip4_addr("127.0.0.1", 0, address) == 0, "uv_ip4_addr");
  CHECK(udx_socket_bind(socket, (struct sockaddr *) address, 0) == 0, "udx_socket_bind");
  CHECK(udx_socket_getsockname(socket, (struct sockaddr *) address, &length) == 0, "udx_socket_getsockname");
}

int main(void) {
  struct sockaddr_in a, b;
  for (size_t i = 0; i < SENT; i++) out[i] = (char) (i * 31 + i / 251);

  CHECK(uv_loop_init(&loop) == 0, "uv_loop_init");
  CHECK(udx_init(&loop, &udx, NULL) == 0, "udx_init");
  bind_any_port(&asock, &a);
  bind_any_port(&bsock, &b);
  CHECK(udx_stream_init(&udx, &astream, 1, on_close, NULL) == 0, "udx_stream_init");
  CHECK(udx_stream_init(&udx, &bstream, 2, on_close, NULL) == 0, "udx_stream_init");
  CHECK(udx_stream_connect(&astream, &asock, 2, (struct sockaddr *) &b) == 0, "udx_stream_connect");
  CHECK(udx_stream_connect(&bstream, &bsock, 1, (struct sockaddr *) &a) == 0, "udx_stream_connect");
  CHECK(udx_stream_read_start(&astream, on_read) == 0, "udx_stream_read_start");

  uv_buf_t buf = uv_buf_init(out, SENT);
  udx_stream_write_t *write = malloc(udx_stream_write_sizeof(1));
  udx_stream_write_t *end_a = malloc(udx_stream_write_sizeof(1));
  udx_stream_write_t *end_b = malloc(udx_stream_write_sizeof(1));
  CHECK(udx_stream_write(write, &bstream, &buf, 1, NULL) >= 0, "udx_stream_write");
  CHECK(udx_stream_write_end(end_b, &bstream, NULL, 0, NULL) >= 0, "udx_stream_write_end");
  CHECK(udx_stream_write_end(end_a, &astream, NULL, 0, NULL) >= 0, "udx_stream_write_end");
  CHECK(uv_run(&loop, UV_RUN_DEFAULT) == 0, "uv_run");

  CHECK(ended && got == SENT && memcmp(in, out, SENT) == 0, "200,000 bytes arrive unchanged, then the end");
  printf("udx: %zu bytes\n", got);
  DONE();
}
