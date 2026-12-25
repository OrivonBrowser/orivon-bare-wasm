// mq_open() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <mqueue.h>
#include <stdarg.h>
#include "linux_numbers.h"

mqd_t __orivon_mq_open(const char *name, int flags, ...) {
  mode_t mode = 0;
  struct mq_attr *attributes = 0;
  struct mq_attr wire;
  if (flags & L_CREAT) {
    va_list list;
    va_start(list, flags);
    mode = va_arg(list, mode_t);
    attributes = va_arg(list, struct mq_attr *);
    va_end(list);
  }
  if (attributes) {
    wire = *attributes;
    wire.mq_flags = wire_bits((int)wire.mq_flags);
    attributes = &wire;
  }
  return mq_open(name, wire_flags(flags), mode, attributes);
}
