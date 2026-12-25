// mq_getattr() and mq_setattr() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <mqueue.h>
#include "linux_numbers.h"

int __orivon_mq_getattr(mqd_t queue, struct mq_attr *out) {
  int result = mq_getattr(queue, out);
  if (!result) out->mq_flags = linux_flags((int)out->mq_flags) & L_NONBLOCK;
  return result;
}

int __orivon_mq_setattr(mqd_t queue, const struct mq_attr *restrict in, struct mq_attr *restrict old) {
  struct mq_attr wire = *in;
  wire.mq_flags = wire_bits((int)in->mq_flags);
  int result = mq_setattr(queue, &wire, old);
  if (!result && old) old->mq_flags = linux_flags((int)old->mq_flags) & L_NONBLOCK;
  return result;
}
