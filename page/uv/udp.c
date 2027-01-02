// The sockets, names and network cards of uv.h, over what a page has: see page.h. A datagram is given to the page in the call that sends it and is
// never refused for want of room, as a system does that queues it, so uv_udp_try_send() never answers UV_EAGAIN.

#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "page.h"
#include "uv-internal.h"

page_datagram_t page_datagram;

static uv_udp_t **sockets; // by the number the page has for each
static size_t sockets_room;

static uint32_t
add_socket (uv_udp_t *handle) {
  size_t at = 1;
  while (at < sockets_room && sockets[at] != NULL) at++;
  if (at >= sockets_room) {
    size_t room = sockets_room == 0 ? 16 : sockets_room * 2;
    uv_udp_t **grown = realloc(sockets, room * sizeof(*sockets));
    if (grown == NULL) return 0;
    memset(grown + sockets_room, 0, (room - sockets_room) * sizeof(*sockets));
    sockets = grown;
    sockets_room = room;
  }
  sockets[at] = handle;
  return at;
}

static int
write_address (const struct sockaddr *addr) {
  if (addr->sa_family == AF_INET) {
    const struct sockaddr_in *in = (const struct sockaddr_in *) addr;
    page_datagram.family = 4;
    page_datagram.port = ntohs(in->sin_port);
    memcpy(page_datagram.address, &in->sin_addr, 4);
    return 0;
  }
  if (addr->sa_family == AF_INET6) {
    const struct sockaddr_in6 *in6 = (const struct sockaddr_in6 *) addr;
    page_datagram.family = 6;
    page_datagram.port = ntohs(in6->sin6_port);
    memcpy(page_datagram.address, &in6->sin6_addr, 16);
    return 0;
  }
  return UV_EINVAL;
}

static socklen_t
read_address (struct sockaddr_storage *addr) {
  memset(addr, 0, sizeof(*addr));
  if (page_datagram.family == 4) {
    struct sockaddr_in *in = (struct sockaddr_in *) addr;
    in->sin_family = AF_INET;
    in->sin_port = htons(page_datagram.port);
    memcpy(&in->sin_addr, page_datagram.address, 4);
    return sizeof(*in);
  }
  struct sockaddr_in6 *in6 = (struct sockaddr_in6 *) addr;
  in6->sin6_family = AF_INET6;
  in6->sin6_port = htons(page_datagram.port);
  memcpy(&in6->sin6_addr, page_datagram.address, 16);
  return sizeof(*in6);
}

int
uv_udp_init (uv_loop_t *loop, uv_udp_t *handle) {
  memset(handle, 0, sizeof(*handle));
  handle->loop = loop;
  handle->type = UV_UDP;
  handle->ttl = 64;
  return 0;
}

int
uv_udp_bind (uv_udp_t *handle, const struct sockaddr *addr, unsigned int flags) {
  if (handle->socket != 0 || (handle->flags & PAGE_UV_CLOSING)) return UV_EINVAL;
  int err = write_address(addr);
  if (err < 0) return err;

  uint32_t socket = add_socket(handle);
  if (socket == 0) return UV_ENOMEM;

  handle->family = addr->sa_family;
  memcpy(&handle->address, page_datagram.address, sizeof(handle->address));

  int port = page_udp_bind(socket, flags);
  if (port < 0) {
    sockets[socket] = NULL;
    return port;
  }

  handle->socket = socket;
  handle->port = port;
  return 0;
}

int
uv_udp_getsockname (const uv_udp_t *handle, struct sockaddr *name, int *namelen) {
  if (handle->socket == 0) return UV_EBADF;
  struct sockaddr_storage addr;
  memset(&addr, 0, sizeof(addr));
  int length;
  if (handle->family == AF_INET) {
    struct sockaddr_in *in = (struct sockaddr_in *) &addr;
    in->sin_family = AF_INET;
    in->sin_port = htons(handle->port);
    memcpy(&in->sin_addr, &handle->address, 4);
    length = sizeof(*in);
  } else {
    struct sockaddr_in6 *in6 = (struct sockaddr_in6 *) &addr;
    in6->sin6_family = AF_INET6;
    in6->sin6_port = htons(handle->port);
    in6->sin6_addr = handle->address;
    length = sizeof(*in6);
  }
  memcpy(name, &addr, length < *namelen ? length : *namelen);
  *namelen = length;
  return 0;
}

void
page_uv_udp_close (uv_udp_t *handle) {
  handle->flags &= ~PAGE_UV_ACTIVE;
  handle->recv_cb = NULL;
  if (handle->socket == 0) return;
  page_udp_close(handle->socket);
  sockets[handle->socket] = NULL;
  handle->socket = 0;
}

// Not a descriptor of a system: only udx_socket_t's own io functions take it back (udx-io.c).
int
uv_fileno (const uv_handle_t *handle, uv_os_fd_t *fd) {
  if (handle->type != UV_UDP || ((const uv_udp_t *) handle)->socket == 0) return UV_EBADF;
  *fd = (int) ((const uv_udp_t *) handle)->socket;
  return 0;
}

static int
buffer_size (uv_handle_t *handle, bool receive, int *value) {
  if (value == NULL || handle->type != UV_UDP) return UV_EINVAL;
  const uv_udp_t *udp = (const uv_udp_t *) handle;
  if (udp->socket == 0) return UV_EBADF;
  int size = page_udp_buffer_size(udp->socket, receive, *value);
  if (size < 0) return size;
  if (*value == 0) *value = size;
  return 0;
}

int
uv_send_buffer_size (uv_handle_t *handle, int *value) {
  return buffer_size(handle, false, value);
}

int
uv_recv_buffer_size (uv_handle_t *handle, int *value) {
  return buffer_size(handle, true, value);
}

int
uv_udp_set_ttl (uv_udp_t *handle, int ttl) {
  if (ttl < 1 || ttl > 255) return UV_EINVAL;
  if (handle->socket == 0) return UV_EBADF;
  handle->ttl = ttl;
  return 0;
}

int
uv_udp_set_membership (uv_udp_t *handle, const char *multicast_addr, const char *interface_addr, uv_membership membership) {
  return uv_udp_set_source_membership(handle, multicast_addr, interface_addr, NULL, membership);
}

int
uv_udp_set_source_membership (uv_udp_t *handle, const char *multicast_addr, const char *interface_addr, const char *source_addr, uv_membership membership) {
  if (handle->socket == 0) return UV_EBADF;
  return page_udp_membership(handle->socket, multicast_addr, interface_addr, source_addr, membership == UV_JOIN_GROUP);
}

int
uv_udp_set_multicast_loop (uv_udp_t *handle, int on) {
  if (handle->socket == 0) return UV_EBADF;
  return page_udp_multicast_loop(handle->socket, on != 0);
}

int
uv_udp_set_multicast_interface (uv_udp_t *handle, const char *interface_addr) {
  if (handle->socket == 0) return UV_EBADF;
  return page_udp_multicast_interface(handle->socket, interface_addr);
}

int
uv_udp_try_send (uv_udp_t *handle, const uv_buf_t bufs[], unsigned int nbufs, const struct sockaddr *addr) {
  if (handle->socket == 0) return UV_EBADF;
  if (addr == NULL) return UV_EINVAL;

  size_t length = 0;
  for (unsigned int i = 0; i < nbufs; i++) length += bufs[i].len;
  if (length > PAGE_DATAGRAM_MAX) return UV_EMSGSIZE;

  int err = write_address(addr);
  if (err < 0) return err;

  uint8_t *at = page_datagram.data;
  for (unsigned int i = 0; i < nbufs; i++) {
    memcpy(at, bufs[i].base, bufs[i].len);
    at += bufs[i].len;
  }
  page_datagram.socket = handle->socket;
  page_datagram.length = length;
  page_datagram.ttl = handle->ttl;
  page_udp_send();
  return (int) length;
}

int
uv_udp_send (uv_udp_send_t *req, uv_udp_t *handle, const uv_buf_t bufs[], unsigned int nbufs, const struct sockaddr *addr, uv_udp_send_cb send_cb) {
  int sent = uv_udp_try_send(handle, bufs, nbufs, addr);
  if (sent == UV_EBADF || sent == UV_EINVAL) return sent;
  req->handle = handle;
  req->cb = send_cb;
  req->status = sent < 0 ? sent : 0;
  page_uv_sent(req);
  return 0;
}

int
uv_udp_recv_start (uv_udp_t *handle, uv_alloc_cb alloc_cb, uv_udp_recv_cb recv_cb) {
  if (alloc_cb == NULL || recv_cb == NULL || (handle->flags & PAGE_UV_CLOSING)) return UV_EINVAL;
  if (handle->socket == 0) return UV_EBADF;
  handle->alloc_cb = alloc_cb;
  handle->recv_cb = recv_cb;
  handle->flags |= PAGE_UV_ACTIVE;
  return 0;
}

void
page_receive (void) {
  uv_udp_t *handle = page_datagram.socket < sockets_room ? sockets[page_datagram.socket] : NULL;
  if (handle == NULL || handle->recv_cb == NULL) return;

  uv_buf_t buf = {0};
  handle->alloc_cb((uv_handle_t *) handle, PAGE_DATAGRAM_MAX, &buf);
  if (buf.base == NULL || buf.len == 0) return handle->recv_cb(handle, UV_ENOBUFS, &buf, NULL, 0);

  struct sockaddr_storage addr;
  read_address(&addr);
  size_t length = page_datagram.length;
  unsigned int flags = 0;
  if (length > buf.len) {
    length = buf.len;
    flags |= UV_UDP_PARTIAL;
  }
  memcpy(buf.base, page_datagram.data, length);
  handle->recv_cb(handle, (ssize_t) length, &buf, (struct sockaddr *) &addr, flags);
}

int
uv_ip4_addr (const char *ip, int port, struct sockaddr_in *addr) {
  memset(addr, 0, sizeof(*addr));
  addr->sin_family = AF_INET;
  addr->sin_port = htons(port);
  return inet_pton(AF_INET, ip, &addr->sin_addr) == 1 ? 0 : UV_EINVAL;
}

// A zone names a card, and a page is told of none.
int
uv_ip6_addr (const char *ip, int port, struct sockaddr_in6 *addr) {
  memset(addr, 0, sizeof(*addr));
  addr->sin6_family = AF_INET6;
  addr->sin6_port = htons(port);
  char bare[INET6_ADDRSTRLEN];
  size_t length = strcspn(ip, "%");
  if (length >= sizeof(bare)) return UV_EINVAL;
  memcpy(bare, ip, length);
  bare[length] = '\0';
  return inet_pton(AF_INET6, bare, &addr->sin6_addr) == 1 ? 0 : UV_EINVAL;
}

int
uv_ip4_name (const struct sockaddr_in *src, char *dst, size_t size) {
  return inet_ntop(AF_INET, &src->sin_addr, dst, size) == NULL ? UV_EINVAL : 0;
}

int
uv_ip6_name (const struct sockaddr_in6 *src, char *dst, size_t size) {
  return inet_ntop(AF_INET6, &src->sin6_addr, dst, size) == NULL ? UV_EINVAL : 0;
}

int
uv_getaddrinfo (uv_loop_t *loop, uv_getaddrinfo_t *req, uv_getaddrinfo_cb getaddrinfo_cb, const char *node, const char *service, const struct addrinfo *hints) {
  if (node == NULL || service != NULL || getaddrinfo_cb == NULL) return UV_EINVAL;
  req->loop = loop;
  req->getaddrinfo_cb = getaddrinfo_cb;
  int family = hints == NULL || hints->ai_family == AF_UNSPEC ? 0 : hints->ai_family == AF_INET6 ? 6 : 4;
  return page_resolve(req, node, family);
}

typedef struct {
  struct addrinfo info;
  struct sockaddr_storage addr;
} resolved_t;

void
page_resolved (void *request, int status) {
  uv_getaddrinfo_t *req = request;
  resolved_t *answer = NULL;
  if (status == 0) {
    answer = calloc(1, sizeof(*answer));
    if (answer == NULL) status = UV_ENOMEM;
  }
  if (answer != NULL) {
    page_datagram.port = 0;
    answer->info.ai_addrlen = read_address(&answer->addr);
    answer->info.ai_addr = (struct sockaddr *) &answer->addr;
    answer->info.ai_family = answer->addr.ss_family;
    answer->info.ai_socktype = SOCK_STREAM;
  }
  req->getaddrinfo_cb(req, status, answer == NULL ? NULL : &answer->info);
}

void
uv_freeaddrinfo (struct addrinfo *ai) {
  free(ai);
}

static void
read_card (const page_interface_t *card, const uint8_t *address, void *into) {
  page_datagram.family = card->family;
  page_datagram.port = 0;
  memcpy(page_datagram.address, address, 16);
  struct sockaddr_storage addr;
  socklen_t length = read_address(&addr);
  if (card->family == 6) ((struct sockaddr_in6 *) &addr)->sin6_scope_id = card->scope_id;
  memcpy(into, &addr, length);
}

int
uv_interface_addresses (uv_interface_address_t **addresses, int *count) {
  *addresses = NULL;
  *count = 0;
  int found = page_interfaces();
  if (found <= 0) return found;

  const page_interface_t *cards = (const page_interface_t *) page_datagram.data;
  size_t names = 0;
  for (int i = 0; i < found; i++) names += strnlen(cards[i].name, sizeof(cards[i].name)) + 1;

  uv_interface_address_t *list = calloc(1, found * sizeof(*list) + names);
  if (list == NULL) return UV_ENOMEM;

  char *name = (char *) (list + found);
  for (int i = 0; i < found; i++) {
    size_t length = strnlen(cards[i].name, sizeof(cards[i].name));
    memcpy(name, cards[i].name, length);
    list[i].name = name;
    name += length + 1;
    memcpy(list[i].phys_addr, cards[i].phys_addr, sizeof(list[i].phys_addr));
    list[i].is_internal = cards[i].internal;
    read_card(&cards[i], cards[i].address, &list[i].address);
    read_card(&cards[i], cards[i].netmask, &list[i].netmask);
  }

  *addresses = list;
  *count = found;
  return 0;
}

void
uv_free_interface_addresses (uv_interface_address_t *addresses, int count) {
  (void) count;
  free(addresses);
}
