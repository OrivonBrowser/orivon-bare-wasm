// What membarrier refuses; which barriers it offers is the machine's business.
// covers: f:syscall
#include <errno.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <unistd.h>

int main (void)
{
	int asked[][2] = { { -1, 0 }, { 0, 1 }, { 1 << 30, 0 } };
	for (int i = 0; i < 3; i++) {
		long r = syscall(SYS_membarrier, asked[i][0], asked[i][1], 0);
		printf("command %d flags %d: %s\n", asked[i][0], asked[i][1], r == -1 && errno == EINVAL ? "EINVAL" : "other");
	}
	printf("query answers: %s\n", syscall(SYS_membarrier, 0, 0, 0) >= 0 ? "a mask" : "an error");
	return 0;
}
