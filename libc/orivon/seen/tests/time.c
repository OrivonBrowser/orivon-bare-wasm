// Calendar time without a zone, and strptime.
// covers: f:difftime f:gmtime f:gmtime_r f:strptime f:timegm
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static void show(const char *label, const struct tm *t) {
	if (!t) { printf("%s: null, errno %s\n", label, errno == EOVERFLOW ? "EOVERFLOW" : "other"); return; }
	printf("%s: %d-%02d-%02d %02d:%02d:%02d wday %d yday %d dst %d off %ld\n", label, t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
	       t->tm_hour, t->tm_min, t->tm_sec, t->tm_wday, t->tm_yday, t->tm_isdst, (long)t->tm_gmtoff);
}

static void parse(const char *text, const char *format) {
	struct tm t;
	memset(&t, 0, sizeof t);
	const char *end = strptime(text, format, &t);
	if (!end) { printf("strptime %s with %s: no\n", text, format); return; }
	printf("strptime %s with %s: rest '%s' %d-%d-%d %d:%d:%d wday %d yday %d\n", text, format, end, t.tm_year + 1900, t.tm_mon + 1,
	       t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec, t.tm_wday, t.tm_yday);
}

int main(void) {
	static const long long times[] = { 0, -1, 1, 86399, 86400, 951782399, 951782400, 2147483647LL, 2147483648LL, 4102444800LL, -2208988800LL, 253402300800LL };
	for (size_t i = 0; i < sizeof times / sizeof *times; i++) {
		time_t at = times[i];
		struct tm own, *got = gmtime_r(&at, &own);
		char label[64];
		snprintf(label, sizeof label, "gmtime_r %lld", times[i]);
		show(label, got);
		printf("same pointer %d\n", got == &own);
		struct tm copy = own;
		printf("timegm back %d\n", timegm(&copy) == at);
		struct tm *shared = gmtime(&at);
		printf("gmtime agrees %d\n", shared && !memcmp(&shared->tm_sec, &own.tm_sec, 9 * sizeof(int)));
	}
	/* a year that does not fit in an int */
	time_t huge = LLONG_MAX;
	struct tm own;
	errno = 0;
	show("gmtime of the largest time", gmtime(&huge));
	errno = 0;
	show("gmtime_r of the largest time", gmtime_r(&huge, &own));
	/* timegm normalises what is out of range, and ignores the zone and tm_isdst */
	struct tm wild = { .tm_year = 70, .tm_mon = 14, .tm_mday = 40, .tm_hour = -1, .tm_min = 61, .tm_sec = -1, .tm_isdst = 1 };
	time_t made = timegm(&wild);
	printf("timegm normalised %lld\n", (long long)made);
	show("its fields", &wild);
	struct tm before = { .tm_year = 69, .tm_mon = 11, .tm_mday = 31, .tm_hour = 23, .tm_min = 59, .tm_sec = 59 };
	printf("timegm before the epoch %lld\n", (long long)timegm(&before));
	printf("difftime %.1f %.1f %.1f\n", difftime(10, 3), difftime(3, 10), difftime(0, 0));
	printf("difftime wide %.1f\n", difftime((time_t)4000000000LL, (time_t)-4000000000LL));
	double (*volatile difference)(time_t, time_t) = difftime;
	printf("difftime by address %.1f\n", difference(7, 2));
	parse("2024-02-29 13:05:09", "%Y-%m-%d %H:%M:%S");
	parse("2024-02-29", "%F");
	parse("13:05", "%R");
	parse("Thu, 29 Feb 2024", "%a, %d %b %Y");
	parse("thursday february 29 2024", "%A %B %d %Y");
	parse("12/31/99", "%D");
	parse("01:02:03 PM", "%I:%M:%S %p");
	parse("12:00:00 AM", "%r");
	parse("060", "%j");
	parse("  5 rest", "%d");
	parse("19 2024", "%C %y");
	parse("68", "%y");
	parse("69", "%y");
	parse("1709211909", "%s");
	parse("2024x", "%Y");
	parse("32", "%d");
	parse("13", "%m");
	parse("25", "%H");
	parse("Fbruary", "%B");
	parse("50%", "%d%%");
	parse("a b", "a%nb");
	parse("", "%Y");
	parse("abc", "");
	return 0;
}
