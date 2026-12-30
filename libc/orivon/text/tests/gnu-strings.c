// covers: f:basename
// What a program built for Linux finds in <string.h> with _GNU_SOURCE, and beside it <libgen.h>, whose basename is POSIX's.
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
	static const char *p[] = { "/usr/lib", "/usr/", "usr", "/", ".", "..", "", "a/b", "//x//y", "file.c" };
	for (int i = 0; i < 10; i++) printf("basename [%s] -> [%s]\n", p[i], basename(p[i]));
	const char *lit = "/one/two"; printf("inside the argument: %d\n", basename(lit) == lit + 5);
	char *(*f)(const char *) = basename; printf("by pointer: %s\n", f("x/y"));
	return 0;
}
