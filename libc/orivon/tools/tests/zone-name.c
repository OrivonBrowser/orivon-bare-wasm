// The zone name strftime prints for a struct tm: the one in the structure, and where a program built the structure itself
// and left none, the zone's own, as jq and programs that fill a struct tm by hand rely on.
// covers: f:strftime f:strftime_l
#define _GNU_SOURCE
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void show (const char *what, const struct tm *tm)
{
	char out[64] = "?";
	size_t n = strftime(out, sizeof out, "[%Z]", tm);
	printf("%s: %zu %s\n", what, n, out);
	locale_t c = newlocale(LC_ALL_MASK, "C", (locale_t)0);
	strftime_l(out, sizeof out, "[%Z]", tm, c);
	printf("%s, strftime_l: %s\n", what, out);
	freelocale(c);
}

int main (void)
{
	setenv("TZ", "UTC", 1);
	struct tm tm;
	memset(&tm, 0, sizeof tm);
	tm.tm_year = 70; tm.tm_mday = 1;
	show("built by hand", &tm);
	tm.tm_isdst = -1;
	show("built by hand, isdst unknown", &tm);
	time_t t = 0;
	localtime_r(&t, &tm);
	show("localtime", &tm);
	tm.tm_zone = "XYZ";
	show("its own name", &tm);
	tm.tm_zone = "";
	show("an empty name", &tm);
	memset(&tm, 0, sizeof tm);
	strptime("2001-02-03", "%Y-%m-%d", &tm);
	show("strptime", &tm);
	return 0;
}
