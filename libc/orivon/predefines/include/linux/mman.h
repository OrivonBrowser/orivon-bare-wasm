/* The kernel's names for mmap and mlock2, which a program includes once it knows it is on Linux (OpenSSL does). The numbers
   are sys/mman.h's, Linux's own. */
#ifndef _LINUX_MMAN_H
#define _LINUX_MMAN_H

#include <sys/mman.h>

#ifndef MLOCK_ONFAULT
#define MLOCK_ONFAULT 0x01
#endif

#endif
