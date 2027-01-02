// libudx's io.h for a page, in place of its io_posix.c: what it asks the system itself, past libuv. A page is told neither the largest packet of a
// route nor allowed to forbid that one is cut up on the way, so libudx finds the size by sending probes, as it does where a system does not say.

#include "io.h"

int
udx__get_link_mtu (const struct sockaddr *addr) {
  (void) addr;
  return -1;
}

int
udx__udp_set_dontfrag (uv_os_sock_t fd, bool is_ipv6) {
  (void) fd;
  (void) is_ipv6;
  return UV_ENOTSUP;
}

int
udx__get_socket_ttl (udx_socket_t *socket) {
  return socket->uv_udp.ttl;
}
