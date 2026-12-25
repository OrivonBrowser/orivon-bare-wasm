// A read or a write on a descriptor that is not open for it is EBADF, which shells print for `>&3` on a read-only 3.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/uio.h>
#include <unistd.h>

#define SHOW(call) do { errno = 0; long r = (long)(call); printf("%s: %ld %s\n", #call, r, errno == EBADF ? "EBADF" : errno ? "other" : ""); } while (0)

int main(void)
{
	char c = 'x';
	struct iovec one = { &c, 1 };
	int w = open("f", O_CREAT | O_WRONLY, 0600);
	int r = open("f", O_RDONLY);
	SHOW(read(w, &c, 1));
	SHOW(readv(w, &one, 1));
	SHOW(write(r, &c, 1));
	SHOW(writev(r, &one, 1));
	SHOW(write(open(".", O_RDONLY), &c, 1));
	return 0;
}
