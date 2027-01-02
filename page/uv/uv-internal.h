#ifndef PAGE_UV_INTERNAL_H
#define PAGE_UV_INTERNAL_H

#include "uv.h"

enum {
  PAGE_UV_ACTIVE = 1,
  PAGE_UV_CLOSING = 2
};

void page_uv_sent (uv_udp_send_t *req);
void page_uv_udp_close (uv_udp_t *handle);

#endif // PAGE_UV_INTERNAL_H
