// The mapping flags are the C library's own; what only the kernel's header names is added.
#ifndef _ORIVON_LINUX_MMAN_H
#define _ORIVON_LINUX_MMAN_H
#include <linux/types.h>
#include <sys/mman.h>
#ifndef MREMAP_MAYMOVE
#define MREMAP_MAYMOVE 1
#define MREMAP_FIXED 2
#define MREMAP_DONTUNMAP 4
#endif
#define OVERCOMMIT_GUESS 0
#define OVERCOMMIT_ALWAYS 1
#define OVERCOMMIT_NEVER 2
#endif
