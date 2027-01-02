#ifndef PAGE_H
#define PAGE_H

// What uv.c and udp.c ask of the page, and what the page hands them. napi.c carries it over Node-API; ../../plugin/runtime/page/ is the other side.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "uv.h"

#define PAGE_DATAGRAM_MAX 65536

// One datagram, on its way out or in, or an address. The page reads and writes it in place.
typedef struct {
  uint32_t socket;
  uint32_t length;
  uint16_t port;
  uint16_t family; // 4 or 6
  uint32_t ttl;
  uint8_t address[16]; // the first 4 of them for family 4
  uint8_t data[PAGE_DATAGRAM_MAX];
} page_datagram_t;

// One address of a network card.
typedef struct {
  uint8_t family;
  uint8_t internal;
  uint8_t phys_addr[6];
  uint8_t address[16];
  uint8_t netmask[16];
  uint32_t scope_id;
  char name[52];
} page_interface_t;

#define PAGE_INTERFACES_MAX (PAGE_DATAGRAM_MAX / sizeof(page_interface_t))

extern page_datagram_t page_datagram;

// Asks for page_turn(): as soon as what runs now is done, and after `ms`; a negative `ms` asks for no later one.
void page_wake (void);
void page_wake_after (double ms);

// Each answers 0 or more, or a uv_errno_t. page_udp_bind() answers the port and takes page_datagram's address and port; page_udp_send() takes all of page_datagram.
int page_udp_bind (uint32_t socket, unsigned int flags);
void page_udp_send (void);
void page_udp_close (uint32_t socket);
// `value` 0 reads the size.
int page_udp_buffer_size (uint32_t socket, bool receive, int value);
int page_udp_membership (uint32_t socket, const char *group, const char *interface_addr, const char *source, bool join);
int page_udp_multicast_loop (uint32_t socket, bool on);
int page_udp_multicast_interface (uint32_t socket, const char *interface_addr);
// Writes page_interface_t records where page_datagram's data is and answers how many.
int page_interfaces (void);
// Answers later, with page_resolved().
int page_resolve (void *request, const char *name, int family);

// The page calls these. page_turn() is told which of the two it was asked for with.
void page_turn (bool after);
void page_receive (void); // page_datagram came
void page_resolved (void *request, int status); // to the address in page_datagram
int page_error (const char *name); // the uv_errno_t of a name, UV_UNKNOWN for one that is not listed

#endif // PAGE_H
