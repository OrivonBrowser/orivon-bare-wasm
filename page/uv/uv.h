#ifndef PAGE_UV_H
#define PAGE_UV_H

// The part of libuv's interface that udx-native and sodium-native ask for, for an add-on that lives on a page's own thread. There is no loop
// that waits here: the page's event loop is the loop, and uv.c is called by it (page/README.md). Names, types and values are libuv's
// (https://github.com/libuv/libuv, MIT), so that the add-ons compile as they are; a handle's fields are not, and nothing reads them but uv.c.

#include <errno.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

// Names and words as libuv's uv.h has them; the values of those a system has are this C library's, and the rest are libuv's own.
#define UV_ERRNO_MAP(XX) \
  XX(EACCES, -EACCES, "permission denied") \
  XX(EADDRINUSE, -EADDRINUSE, "address already in use") \
  XX(EADDRNOTAVAIL, -EADDRNOTAVAIL, "address not available") \
  XX(EAFNOSUPPORT, -EAFNOSUPPORT, "address family not supported") \
  XX(EAGAIN, -EAGAIN, "resource temporarily unavailable") \
  XX(EAI_ADDRFAMILY, -3000, "address family not supported") \
  XX(EAI_AGAIN, -3001, "temporary failure") \
  XX(EAI_BADFLAGS, -3002, "bad ai_flags value") \
  XX(EAI_CANCELED, -3003, "request canceled") \
  XX(EAI_FAIL, -3004, "permanent failure") \
  XX(EAI_FAMILY, -3005, "ai_family not supported") \
  XX(EAI_MEMORY, -3006, "out of memory") \
  XX(EAI_NODATA, -3007, "no address") \
  XX(EAI_NONAME, -3008, "unknown node or service") \
  XX(EALREADY, -EALREADY, "connection already in progress") \
  XX(EBADF, -EBADF, "bad file descriptor") \
  XX(EBUSY, -EBUSY, "resource busy or locked") \
  XX(ECANCELED, -ECANCELED, "operation canceled") \
  XX(ECONNRESET, -ECONNRESET, "connection reset by peer") \
  XX(EFAULT, -EFAULT, "bad address in system call argument") \
  XX(EHOSTUNREACH, -EHOSTUNREACH, "host is unreachable") \
  XX(EINVAL, -EINVAL, "invalid argument") \
  XX(EISCONN, -EISCONN, "socket is already connected") \
  XX(EMFILE, -EMFILE, "too many open files") \
  XX(EMSGSIZE, -EMSGSIZE, "message too long") \
  XX(ENETDOWN, -ENETDOWN, "network is down") \
  XX(ENETUNREACH, -ENETUNREACH, "network is unreachable") \
  XX(ENOBUFS, -ENOBUFS, "no buffer space available") \
  XX(ENODEV, -ENODEV, "no such device") \
  XX(ENOENT, -ENOENT, "no such file or directory") \
  XX(ENOMEM, -ENOMEM, "not enough memory") \
  XX(ENOSYS, -ENOSYS, "function not implemented") \
  XX(ENOTCONN, -ENOTCONN, "socket is not connected") \
  XX(ENOTSOCK, -ENOTSOCK, "socket operation on non-socket") \
  XX(ENOTSUP, -ENOTSUP, "operation not supported on socket") \
  XX(EPERM, -EPERM, "operation not permitted") \
  XX(EPIPE, -EPIPE, "broken pipe") \
  XX(ETIMEDOUT, -ETIMEDOUT, "connection timed out") \
  XX(UNKNOWN, -4094, "unknown error") \
  XX(EOF, -4095, "end of file")

typedef enum {
#define XX(name, value, _) UV_##name = value,
  UV_ERRNO_MAP(XX)
#undef XX
    UV_ERRNO_MAX = -4096
} uv_errno_t;

typedef enum {
  UV_UNKNOWN_HANDLE = 0,
  UV_CHECK,
  UV_IDLE,
  UV_TIMER,
  UV_UDP
} uv_handle_type;

typedef struct uv_loop_s uv_loop_t;
typedef struct uv_handle_s uv_handle_t;
typedef struct uv_udp_s uv_udp_t;
typedef struct uv_timer_s uv_timer_t;
typedef struct uv_check_s uv_check_t;
typedef struct uv_idle_s uv_idle_t;
typedef struct uv_udp_send_s uv_udp_send_t;
typedef struct uv_getaddrinfo_s uv_getaddrinfo_t;
typedef struct uv_work_s uv_work_t;
typedef struct uv_interface_address_s uv_interface_address_t;

typedef struct {
  char *base;
  size_t len;
} uv_buf_t;

typedef int uv_file;
typedef int uv_os_sock_t;
typedef int uv_os_fd_t;

// This C library's own headers leave these out where there is no resolver.
struct addrinfo {
  int ai_flags;
  int ai_family;
  int ai_socktype;
  int ai_protocol;
  socklen_t ai_addrlen;
  struct sockaddr *ai_addr;
  char *ai_canonname;
  struct addrinfo *ai_next;
};

typedef void (*uv_close_cb)(uv_handle_t *handle);
typedef void (*uv_alloc_cb)(uv_handle_t *handle, size_t suggested_size, uv_buf_t *buf);
typedef void (*uv_timer_cb)(uv_timer_t *handle);
typedef void (*uv_check_cb)(uv_check_t *handle);
typedef void (*uv_idle_cb)(uv_idle_t *handle);
typedef void (*uv_udp_send_cb)(uv_udp_send_t *req, int status);
typedef void (*uv_udp_recv_cb)(uv_udp_t *handle, ssize_t nread, const uv_buf_t *buf, const struct sockaddr *addr, unsigned flags);
typedef void (*uv_getaddrinfo_cb)(uv_getaddrinfo_t *req, int status, struct addrinfo *res);
typedef void (*uv_work_cb)(uv_work_t *req);
typedef void (*uv_after_work_cb)(uv_work_t *req, int status);

#define UV_HANDLE_FIELDS \
  void *data; \
  uv_loop_t *loop; \
  uv_handle_type type; \
  unsigned int flags; \
  uv_close_cb close_cb; \
  uv_handle_t *next_closing;

struct uv_handle_s {
  UV_HANDLE_FIELDS
};

struct uv_udp_s {
  UV_HANDLE_FIELDS
  uint32_t socket; // what the page knows it by, 0 while it has none
  int family;
  int port;
  int ttl;
  struct in6_addr address;
  uv_alloc_cb alloc_cb;
  uv_udp_recv_cb recv_cb;
};

struct uv_timer_s {
  UV_HANDLE_FIELDS
  uv_timer_cb timer_cb;
  uint64_t timeout;
  uint64_t repeat;
  uint64_t start_id;
  size_t at; // where in the heap
};

struct uv_check_s {
  UV_HANDLE_FIELDS
  uv_check_cb check_cb;
  uv_check_t *prev;
  uv_check_t *next;
};

struct uv_idle_s {
  UV_HANDLE_FIELDS
  uv_idle_cb idle_cb;
  uv_idle_t *prev;
  uv_idle_t *next;
};

struct uv_udp_send_s {
  void *data;
  uv_udp_t *handle;
  uv_udp_send_cb cb;
  int status;
  uv_udp_send_t *next;
};

struct uv_getaddrinfo_s {
  void *data;
  uv_loop_t *loop;
  uv_getaddrinfo_cb getaddrinfo_cb;
};

struct uv_work_s {
  void *data;
  uv_loop_t *loop;
  uv_work_cb work_cb;
  uv_after_work_cb after_work_cb;
  uv_work_t *next;
};

struct uv_interface_address_s {
  char *name;
  char phys_addr[6];
  int is_internal;
  union {
    struct sockaddr_in address4;
    struct sockaddr_in6 address6;
  } address;
  union {
    struct sockaddr_in netmask4;
    struct sockaddr_in6 netmask6;
  } netmask;
};

struct uv_loop_s {
  void *data;
};

typedef enum {
  UV_LEAVE_GROUP = 0,
  UV_JOIN_GROUP
} uv_membership;

enum uv_udp_flags {
  UV_UDP_IPV6ONLY = 1,
  UV_UDP_PARTIAL = 2,
  UV_UDP_REUSEADDR = 4
};

uv_loop_t *uv_default_loop(void);

const char *uv_strerror(int err);
const char *uv_err_name(int err);

uint64_t uv_now(const uv_loop_t *loop);
uint64_t uv_hrtime(void);

uv_buf_t uv_buf_init(char *base, unsigned int len);

int uv_is_active(const uv_handle_t *handle);
void uv_close(uv_handle_t *handle, uv_close_cb close_cb);
int uv_fileno(const uv_handle_t *handle, uv_os_fd_t *fd);
int uv_send_buffer_size(uv_handle_t *handle, int *value);
int uv_recv_buffer_size(uv_handle_t *handle, int *value);

int uv_timer_init(uv_loop_t *loop, uv_timer_t *handle);
int uv_timer_start(uv_timer_t *handle, uv_timer_cb cb, uint64_t timeout, uint64_t repeat);
int uv_timer_stop(uv_timer_t *handle);

int uv_check_init(uv_loop_t *loop, uv_check_t *handle);
int uv_check_start(uv_check_t *handle, uv_check_cb cb);
int uv_check_stop(uv_check_t *handle);

int uv_idle_init(uv_loop_t *loop, uv_idle_t *handle);
int uv_idle_start(uv_idle_t *handle, uv_idle_cb cb);
int uv_idle_stop(uv_idle_t *handle);

int uv_udp_init(uv_loop_t *loop, uv_udp_t *handle);
int uv_udp_bind(uv_udp_t *handle, const struct sockaddr *addr, unsigned int flags);
int uv_udp_getsockname(const uv_udp_t *handle, struct sockaddr *name, int *namelen);
int uv_udp_set_membership(uv_udp_t *handle, const char *multicast_addr, const char *interface_addr, uv_membership membership);
int uv_udp_set_source_membership(uv_udp_t *handle, const char *multicast_addr, const char *interface_addr, const char *source_addr, uv_membership membership);
int uv_udp_set_multicast_loop(uv_udp_t *handle, int on);
int uv_udp_set_multicast_interface(uv_udp_t *handle, const char *interface_addr);
int uv_udp_set_ttl(uv_udp_t *handle, int ttl);
int uv_udp_send(uv_udp_send_t *req, uv_udp_t *handle, const uv_buf_t bufs[], unsigned int nbufs, const struct sockaddr *addr, uv_udp_send_cb send_cb);
int uv_udp_try_send(uv_udp_t *handle, const uv_buf_t bufs[], unsigned int nbufs, const struct sockaddr *addr);
int uv_udp_recv_start(uv_udp_t *handle, uv_alloc_cb alloc_cb, uv_udp_recv_cb recv_cb);

int uv_ip4_addr(const char *ip, int port, struct sockaddr_in *addr);
int uv_ip6_addr(const char *ip, int port, struct sockaddr_in6 *addr);
int uv_ip4_name(const struct sockaddr_in *src, char *dst, size_t size);
int uv_ip6_name(const struct sockaddr_in6 *src, char *dst, size_t size);

int uv_getaddrinfo(uv_loop_t *loop, uv_getaddrinfo_t *req, uv_getaddrinfo_cb getaddrinfo_cb, const char *node, const char *service, const struct addrinfo *hints);
void uv_freeaddrinfo(struct addrinfo *ai);

int uv_interface_addresses(uv_interface_address_t **addresses, int *count);
void uv_free_interface_addresses(uv_interface_address_t *addresses, int count);

int uv_queue_work(uv_loop_t *loop, uv_work_t *req, uv_work_cb work_cb, uv_after_work_cb after_work_cb);

#ifdef __cplusplus
}
#endif

#endif // PAGE_UV_H
