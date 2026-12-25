// flags: -Wcast-qual -Werror
// CPU_ISSET reads a const set, as a program with -Wcast-qual -Werror does on Linux with glibc.
#include <sched.h>
#include <stdio.h>
static int has(const cpu_set_t *set, int i) { return CPU_ISSET(i, set) != 0; }
int main(void)
{
	cpu_set_t set;
	CPU_ZERO(&set);
	CPU_SET(1, &set);
	printf("%d %d\n", has(&set, 1), has(&set, 2));
	return 0;
}
