// The folder $TMPDIR names is there before the program has made one: a file is made in it, as sort, ctags and sponge do.
// covers: f:mkstemp
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(void) {
	const char *dir = getenv("TMPDIR");
	char path[4200];
	snprintf(path, sizeof path, "%s/new.XXXXXX", dir ? dir : "/tmp");
	int fd = mkstemp(path);
	printf("made %d\n", fd >= 0);
	if (fd < 0) { perror("mkstemp"); return 1; }
	printf("wrote %d\n", (int)write(fd, "x", 1));
	printf("removed %d\n", unlink(path) == 0);
	return 0;
}
