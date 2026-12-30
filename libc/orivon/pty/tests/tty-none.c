// /dev/tty in a session with no terminal: no open of it succeeds, whatever it asks for.
// build: fork
// covers: f:fopen f:fork
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static void try (const char *name, int flags)
{
	int fd = open("/dev/tty", flags);
	printf("%s: %s\n", name, fd >= 0 ? "opened" : errno == ENXIO ? "ENXIO" : "other");
}
int main (void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	if (fork() == 0) {
		setsid();
		try("read", O_RDONLY);
		try("write", O_WRONLY);
		try("both", O_RDWR);
		printf("fopen w: %s\n", fopen("/dev/tty", "w") ? "opened" : "refused");
		return 0;
	}
	wait(0);
	return 0;
}
