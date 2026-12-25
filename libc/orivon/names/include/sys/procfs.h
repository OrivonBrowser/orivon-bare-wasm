// The names core dump readers include. There are no registers and no core dumps here.
#ifndef _SYS_PROCFS_H
#define _SYS_PROCFS_H

#include <sys/types.h>
#include <sys/time.h>
#include <sys/user.h>

typedef unsigned long elf_greg_t;
typedef elf_greg_t elf_gregset_t[1];
typedef unsigned long elf_fpregset_t[1];
typedef pid_t lwpid_t;
typedef void *psaddr_t;
typedef elf_gregset_t prgregset_t;
typedef elf_fpregset_t prfpregset_t;

#endif
