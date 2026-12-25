// aio_fsync() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <aio.h>
#include "linux_numbers.h"

int __orivon_aio_fsync(int operation, struct aiocb *request) {
  int wire = operation == (L_SYNC | L_DSYNC) ? O_SYNC : operation == L_DSYNC ? O_DSYNC : -1;
  return aio_fsync(wire, request);
}
