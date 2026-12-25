// build: fork
// A process group lasts as long as one of its members is unwaited, so a shell can put the next part of a pipeline into the
// group of a first part that has already ended.
#include <errno.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
	int go[2];
	pipe(go);
	pid_t first = fork();
	if (first == 0) _exit(0);
	setpgid(first, first);
	usleep(200000);
	pid_t second = fork();
	if (second == 0) {
		char c;
		close(go[1]);
		int r = setpgid(0, first);
		int said = r ? errno : 0;
		read(go[0], &c, 1);
		_exit(said == 0 ? 0 : said == EPERM ? 1 : 2);
	}
	int r = setpgid(second, first);
	printf("parent puts it there: %d %s\n", r, r && errno == EPERM ? "EPERM" : "");
	usleep(200000);
	close(go[1]);
	int status = 0;
	waitpid(second, &status, 0);
	printf("second joins the group of an ended first: %s\n", WEXITSTATUS(status) == 0 ? "0" : WEXITSTATUS(status) == 1 ? "EPERM" : "other");
	while (wait(0) > 0) ;
	return 0;
}
