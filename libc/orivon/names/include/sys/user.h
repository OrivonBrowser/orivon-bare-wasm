// A WebAssembly program has no registers another program could read: only the page's size is here.
#ifndef _SYS_USER_H
#define _SYS_USER_H

#include <limits.h>
#include <unistd.h>

#ifndef PAGE_SIZE
#define PAGE_SIZE 65536
#endif
#define PAGE_SHIFT 16
#define PAGE_MASK (~(PAGE_SIZE - 1))

#endif
