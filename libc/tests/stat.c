#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include "check.h"

int main(void)
{
	struct stat st;
	int fd;

	mkdir("dir", 0755);
	fd = open("prog", O_CREAT | O_WRONLY | O_TRUNC, 0755);
	CHECK(fd >= 0, "create");
	CHECK(fstat(fd, &st) == 0 && (st.st_mode & S_IXUSR) && (st.st_mode & S_IRUSR), "fstat: file readable and executable");
	close(fd);
	CHECK(stat("prog", &st) == 0 && S_ISREG(st.st_mode) && (st.st_mode & 0777) == 0755, "stat: file 0755");
	CHECK(access("prog", X_OK) == 0, "access agrees");
	CHECK(stat("dir", &st) == 0 && S_ISDIR(st.st_mode) && (st.st_mode & 0777) == 0755, "stat: folder 0755");
	unlink("prog");
	rmdir("dir");
	DONE();
}
