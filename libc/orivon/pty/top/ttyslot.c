#include <unistd.h>

/* The place of the terminal in /etc/ttys, which no Linux has any more: 0, as it answers there. */
int ttyslot(void)
{
	return 0;
}
