// The part of the kernel's linux/socket.h that its other headers use; the socket calls are sys/socket.h's.
#ifndef _LINUX_SOCKET_H
#define _LINUX_SOCKET_H
#include <sys/socket.h>
typedef unsigned short __kernel_sa_family_t;
#define __kernel_sockaddr_storage sockaddr_storage
#endif
