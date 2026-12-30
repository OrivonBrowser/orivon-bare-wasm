// <fcntl.h> has the file type bits and no test of them: a program asks "#ifdef S_ISREG" whether stat() is declared.
// covers: f:stat
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#ifdef S_ISREG
#define FROM_FCNTL 1
#else
#define FROM_FCNTL 0
#endif
#include <sys/stat.h>

int main(void) {
	printf("S_ISREG after <fcntl.h> alone: %d\n", FROM_FCNTL);
	printf("S_IFMT after <fcntl.h> alone: %d\n", S_IFMT == 0170000);
	struct stat st;
	if (stat("/dev/null", &st)) return 1;
	printf("chr %d reg %d dir %d\n", !!S_ISCHR(st.st_mode), !!S_ISREG(st.st_mode), !!S_ISDIR(st.st_mode));
	return 0;
}
