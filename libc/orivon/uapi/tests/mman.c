// linux/mman.h, linux/memfd.h and linux/prctl.h beside the C library's own headers, as OpenSSL and others include them.
#include <sys/mman.h>
#include <sys/prctl.h>
#include <linux/mman.h>
#include <linux/memfd.h>
#include <linux/prctl.h>
#include <stdio.h>
int main(void)
{
	printf("%d %d %d %d\n", MREMAP_MAYMOVE, OVERCOMMIT_NEVER, MAP_PRIVATE, MFD_CLOEXEC);
	printf("%d\n", PR_SET_NAME);
	return 0;
}
