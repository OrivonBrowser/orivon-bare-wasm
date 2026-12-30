#ifndef _LINUX_IF_H
#define _LINUX_IF_H

#include <net/if.h>
#include <linux/types.h>

/* <net/if.h> leaves it out of strict C, where the kernel's own headers still use it. */
#ifndef IFNAMSIZ
#define IFNAMSIZ 16
#endif

#ifndef IFF_LOWER_UP
#define IFF_LOWER_UP (1 << 16)
#define IFF_DORMANT (1 << 17)
#define IFF_ECHO (1 << 18)
#endif

enum {
	IF_OPER_UNKNOWN,
	IF_OPER_NOTPRESENT,
	IF_OPER_DOWN,
	IF_OPER_LOWERLAYERDOWN,
	IF_OPER_TESTING,
	IF_OPER_DORMANT,
	IF_OPER_UP,
};

#endif
