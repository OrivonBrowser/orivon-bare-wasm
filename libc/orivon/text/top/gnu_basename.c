// glibc's basename, the one <string.h> declares with _GNU_SOURCE: what follows the last slash, the argument never written to.
#include <string.h>

char *__orivon_gnu_basename(const char *s)
{
	const char *p = strrchr(s, '/');
	return (char *)(p ? p + 1 : s);
}
