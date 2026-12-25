// mkostemp() and mkostemps() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <stdlib.h>
#include "linux_numbers.h"

int __orivon_mkostemp(char *name, int flags) { return mkostemp(name, wire_bits(flags)); }
int __orivon_mkostemps(char *name, int suffix, int flags) { return mkostemps(name, suffix, wire_bits(flags)); }
