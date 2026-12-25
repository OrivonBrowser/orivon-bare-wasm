// posix_openpt() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <stdlib.h>
#include "linux_numbers.h"

int __orivon_posix_openpt(int flags) { return posix_openpt(wire_flags(flags)); }
