// A collating symbol and an equivalence class of one character, as bash and grep programs write them.
// covers: f:regexec
#include <regex.h>
#include <stdio.h>

static void try(const char *pattern, const char *text)
{
	regex_t re;
	int made = regcomp(&re, pattern, REG_EXTENDED | REG_NOSUB);
	printf("%s on %s: %s\n", pattern, text, made ? "refused" : regexec(&re, text, 0, 0, 0) ? "no" : "yes");
	if (!made) regfree(&re);
}

int main(void)
{
	try("[[=d=]]", "d");
	try("[[.-.]a]", "-");
	try("[^[=d=]x]", "d");
	try("[[.a.]-c]+", "b");
	try("[[=ab=]]", "a");
	return 0;
}
