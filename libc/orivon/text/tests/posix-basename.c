// covers: f:basename
// <libgen.h> after <string.h>: the name is POSIX's, which may write to its argument.
#include <string.h>
#include <libgen.h>
#include <stdio.h>

int main(void) {
	static const char *p[] = { "/usr/lib", "/usr/", "usr", "/", ".", "..", "", "a/b", "//x//y", "file.c", "a///", "///" };
	for (int i = 0; i < 12; i++) { char b[32]; strcpy(b, p[i]); printf("basename [%s] -> [%s]\n", p[i], basename(b)); }
	printf("null: %s\n", basename(0));
	char *(*f)(char *) = basename; char x[] = "x/y/"; printf("by pointer: %s, argument now [%s]\n", f(x), x);
	return 0;
}
