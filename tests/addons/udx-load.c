// udx-load <pairs> <bytes>: <pairs> pairs of UDX sockets on loopback, each sending <bytes> over one stream, all at once.
// Prints the time, the rate and whether every byte arrived as sent; exit 0 only if all did.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <udx.h>
#include <uv.h>

#define CHUNK 65536

typedef struct {
  udx_socket_t a, b;
  udx_stream_t from, to;
  udx_stream_write_t *write;
  uint8_t *data;
  size_t length, got;
  int bad;
} pair_t;

static uv_loop_t loop;
static udx_t udx;
static int left;
static pair_t *pairs;
static int count;

static uint8_t byte_at(size_t i, int pair) { return (uint8_t) (i * 31 + (i >> 11) + pair); }

static void on_read(udx_stream_t *stream, ssize_t length, const uv_buf_t *buf) {
  pair_t *p = stream->data;
  if (length < 0) return;
  for (ssize_t i = 0; i < length; i++) p->bad |= (uint8_t) buf->base[i] != byte_at(p->got + i, (int) (p - pairs));
  p->got += length;
  if (p->got != p->length) return;
  if (--left) return;
  for (int i = 0; i < count; i++) {
    udx_stream_destroy(&pairs[i].from);
    udx_stream_destroy(&pairs[i].to);
  }
}

static void on_stream_close(udx_stream_t *stream, int status) {
  static int closed;
  if (++closed < count * 2) return;
  for (int i = 0; i < count; i++) {
    udx_socket_close(&pairs[i].a);
    udx_socket_close(&pairs[i].b);
  }
}

static void bind_loopback(udx_socket_t *socket, struct sockaddr_in *address) {
  int size = sizeof(*address);
  assert(udx_socket_init(&udx, socket, NULL) == 0);
  uv_ip4_addr("127.0.0.1", 0, address);
  assert(udx_socket_bind(socket, (struct sockaddr *) address, 0) == 0);
  assert(udx_socket_getsockname(socket, (struct sockaddr *) address, &size) == 0);
}

int main(int argc, char **argv) {
  assert(argc == 3);
  count = atoi(argv[1]);
  size_t length = strtoull(argv[2], NULL, 10);
  pairs = calloc(count, sizeof(pair_t));
  assert(uv_loop_init(&loop) == 0 && udx_init(&loop, &udx, NULL) == 0);
  left = count;
  uint64_t start = uv_hrtime();
  for (int i = 0; i < count; i++) {
    pair_t *p = &pairs[i];
    struct sockaddr_in a, b;
    p->length = length;
    bind_loopback(&p->a, &a);
    bind_loopback(&p->b, &b);
    assert(udx_stream_init(&udx, &p->from, 2 * i + 1, on_stream_close, NULL) == 0);
    assert(udx_stream_init(&udx, &p->to, 2 * i + 2, on_stream_close, NULL) == 0);
    assert(udx_stream_connect(&p->from, &p->a, 2 * i + 2, (struct sockaddr *) &b) == 0);
    assert(udx_stream_connect(&p->to, &p->b, 2 * i + 1, (struct sockaddr *) &a) == 0);
    p->to.data = p;
    assert(udx_stream_read_start(&p->to, on_read) == 0);
    p->data = malloc(length);
    for (size_t j = 0; j < length; j++) p->data[j] = byte_at(j, i);
    size_t chunks = (length + CHUNK - 1) / CHUNK;
    udx_stream_write_t *writes = calloc(chunks, udx_stream_write_sizeof(1));
    for (size_t c = 0; c < chunks; c++) {
      size_t at = c * CHUNK, size = length - at < CHUNK ? length - at : CHUNK;
      uv_buf_t buf = uv_buf_init((char *) p->data + at, size);
      assert(udx_stream_write((udx_stream_write_t *) ((char *) writes + c * udx_stream_write_sizeof(1)), &p->from, &buf, 1, NULL) >= 0);
    }
  }
  uv_run(&loop, UV_RUN_DEFAULT);
  double seconds = (uv_hrtime() - start) / 1e9;
  int whole = 0;
  size_t got = 0;
  for (int i = 0; i < count; i++) whole += !pairs[i].bad && pairs[i].got == length, got += pairs[i].got;
  printf("sockets %d, %zu bytes each: %d of %d whole, %.2f s, %.1f MB/s\n", count * 2, length, whole, count, seconds, got / 1e6 / seconds);
  return whole == count ? 0 : 1;
}
