// popen() and pclose(): reading, writing, two at once, the mode with e, and the status of the right one.
// covers: f:fcntl f:fgets f:fileno f:pclose f:popen
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
	char line[256];
	FILE *a = popen("echo first; exit 4", "r");
	FILE *b = popen("echo second", "re");
	printf("opened: %d %d\n", a != NULL, b != NULL);
	printf("cloexec: %d %d\n", fcntl(fileno(a), F_GETFD) & FD_CLOEXEC, fcntl(fileno(b), F_GETFD) & FD_CLOEXEC);
	if (fgets(line, sizeof line, b)) printf("b: %s", line);
	if (fgets(line, sizeof line, a)) printf("a: %s", line);
	int sa = pclose(a), sb = pclose(b);
	printf("status: %d %d\n", WEXITSTATUS(sa), WEXITSTATUS(sb));

	fflush(stdout);
	FILE *w = popen("sort", "w");
	fputs("pear\napple\n", w);
	printf("sort: %d\n", pclose(w));

	fflush(stdout);
	setenv("WHO", "reader", 1);
	FILE *env = popen("echo $WHO", "r");
	if (fgets(line, sizeof line, env)) printf("env: %s", line);
	pclose(env);

	FILE *many = popen("seq 1 2000", "r");
	long total = 0;
	while (fgets(line, sizeof line, many)) total += atol(line);
	printf("sum: %ld, status %d\n", total, pclose(many));

	errno = 0;
	printf("bad mode: %d\n", popen("true", "x") == NULL);
	FILE *gone = popen("nosuchprogram-x 2>/dev/null", "r");
	printf("missing command: %d\n", WEXITSTATUS(pclose(gone)));
	return 0;
}
