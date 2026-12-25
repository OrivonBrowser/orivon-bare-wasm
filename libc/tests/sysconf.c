// sysconf answers a count or -1, never a number it made of its own table.
#include <stdio.h>
#include <unistd.h>
#include "check.h"

int main(void)
{
	CHECK(sysconf(_SC_PHYS_PAGES) > 0 && sysconf(_SC_AVPHYS_PAGES) > 0, "memory is known");
	CHECK(sysconf(_SC_NPROCESSORS_ONLN) >= 1 && sysconf(_SC_NPROCESSORS_CONF) >= 1, "processors");
	CHECK(sysconf(_SC_PAGESIZE) == 65536 && sysconf(_SC_PAGE_SIZE) == 65536, "the page is WebAssembly's");
	int wrong = 0;
	for (int name = 0; name < 250; name++) {
		long value = sysconf(name);
		if (value < -1) {
			printf("sysconf(%d) = %ld\n", name, value);
			wrong++;
		}
	}
	CHECK(wrong == 0, "no name answers below -1");
	DONE();
}
