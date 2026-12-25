// Names of the library a program brings itself, as gawk and tar do, and the size of a directory entry's name.
#include <argp.h>
#include <dirent.h>
#include <err.h>
#include <regex.h>
#include <stdio.h>
#include <string.h>

const char *argp_program_version = "mine 1";
int regcomp(regex_t *re, const char *pattern, int flags) { return 42; }
void regfree(regex_t *re) {}
void err(int status, const char *format, ...) { puts("own err"); __builtin_trap(); }

int main(void)
{
	regex_t re;
	printf("regcomp %d, version %s\n", regcomp(&re, "a", 0), argp_program_version);
	struct dirent copy;
	printf("d_name %zu\n", sizeof copy.d_name);
	DIR *d = opendir(".");
	struct dirent *e = d ? readdir(d) : 0;
	if (e) copy = *e;
	printf("copied %d\n", e && !strcmp(copy.d_name, e->d_name));
	closedir(d);
	warnx("kept");
	return 0;
}
