// What strftime writes for what it does not know, and strptime's %Z.
// covers: f:strftime
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <time.h>

int main (void)
{
	time_t at = 0;
	struct tm tm = *gmtime(&at);
	const char *formats[] = { "%", "a%", "100%% and %", "%q|x", "%-q|x", "%E", "%O|x", "%Y%", "% d|x", "%1|x" };
	for (int i = 0; i < 10; i++) {
		char out[64];
		memset(out, '#', sizeof out);
		size_t n = strftime(out, sizeof out, formats[i], &tm);
		printf("[%s] -> %zu [%.*s]\n", formats[i], n, (int)n, out);
	}
	char tight[3];
	printf("no room: %zu\n", strftime(tight, sizeof tight, "ab%", &tm));
	const char *given[] = { "CEST 2026", "GMT 2026", "+0200 2026", "2026", "XYZ" };
	for (int i = 0; i < 5; i++) {
		struct tm t = { .tm_isdst = -1 };
		char *p = strptime(given[i], "%Z %Y", &t);
		printf("strptime %s: %s, year %d, isdst %d\n", given[i], p ? "read" : "refused", p ? t.tm_year : 0, t.tm_isdst);
	}
	return 0;
}
