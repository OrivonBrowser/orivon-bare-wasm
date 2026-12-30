// err and warn, qsort_r, aligned memory, the message codeset.
// build: fork
// flags:
// covers: f:errx f:getdtablesize f:pipe f:waitpid
#include <err.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <malloc.h>
#include <libintl.h>
#include <unistd.h>
#include <sys/wait.h>

static int by(const void *a, const void *b, void *arg)
{
	int direction = *(int *)arg;
	return direction * (*(const int *)a / 10 - *(const int *)b / 10);
}


int main(void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	// The program's own name differs between the two builds, so only what follows it is compared.
	int p[2];
	if (pipe(p)) return 1;
	pid_t child = 0;
	FILE *t = tmpfile();
	if (t) {
		int out = dup(1), bad = dup(2);
		dup2(fileno(t), 2);
		errno = ENOENT;
		warn("cannot read %s", "x");
		errno = EACCES;
		warn(NULL);
		warnx("only %d", 1);
		dup2(bad, 2);
		rewind(t);
		char line[256];
		while (fgets(line, sizeof line, t)) {
			char *colon = strstr(line, ": ");
			printf("warning: %s", colon ? colon + 2 : line);
		}
		close(out);
		fclose(t);
	} else puts("no tmpfile");

	int numbers[] = { 52, 11, 57, 30, 13, 51, 2 }, direction = 1;
	qsort_r(numbers, 7, sizeof *numbers, by, &direction);
	for (int i = 0; i < 7; i++) printf("%d ", numbers[i]);
	direction = -1;
	qsort_r(numbers, 7, sizeof *numbers, by, &direction);
	printf("| ");
	for (int i = 0; i < 7; i++) printf("%d ", numbers[i]);
	putchar('\n');
	qsort_r(numbers, 0, sizeof *numbers, by, &direction);
	qsort_r(numbers, 1, sizeof *numbers, by, &direction);

	void *a = memalign(256, 100), *v = valloc(10), *pv = pvalloc(1);
	printf("memalign %d, valloc %d, pvalloc %d, a page given %d\n", a && !((uintptr_t)a % 256),
		v && !((uintptr_t)v % sysconf(_SC_PAGESIZE)), pv && !((uintptr_t)pv % sysconf(_SC_PAGESIZE)),
		malloc_usable_size(pv) >= (size_t)sysconf(_SC_PAGESIZE));
	memset(pv, 1, sysconf(_SC_PAGESIZE));
	free(a), free(v), free(pv);

	char *c = bind_textdomain_codeset("app", NULL);
	printf("codeset before %s\n", c ? c : "none");
	c = bind_textdomain_codeset("app", "UTF-8");
	printf("set %s\n", c ? c : "none");
	c = bind_textdomain_codeset("app", NULL);
	printf("after %s\n", c ? c : "none");
	printf("table size %d\n", getdtablesize() > 100);

	child = fork();
	if (!child) errx(3, "stops");
	int status;
	if (child > 0 && waitpid(child, &status, 0) == child) printf("errx ends with %d\n", WEXITSTATUS(status));
	else puts("no fork here");
	return 0;
}
