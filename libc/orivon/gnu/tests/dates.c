// strptime and strftime on every conversion, flag and width: what of a date was not said follows from what was, and gmtime's zone is GMT.
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>

int main(void)
{
	setenv("TZ", "UTC0", 1);
	tzset();
	static const char *c[][2] = {
		{ "%Y %U %a", "2024 12 Mon" }, { "%Y %W %a", "2024 12 Mon" }, { "%Y %U %w", "2024 0 3" }, { "%Y %W %u", "2024 1 7" }, { "%Y %j", "2024 366" },
		{ "%Y %j", "2023 60" }, { "%G-W%V-%u", "2024-W12-3" }, { "%S", "60" }, { "%S", "61" }, { "%S", "62" }, { "%M", "59" },
		{ "%Y-%m-%d", "2024-02-30" }, { "%y", "68" }, { "%y", "69" }, { "%C%y", "1999" }, { "%C", "20" }, { "%D", "02/29/24" }, { "%F", "2024-02-29" },
		{ "%T", "23:59:60" }, { "%R", "7:5" }, { "%I %p", "12 AM" }, { "%I %p", "12 PM" }, { "%p %I", "PM 1" }, { "%r", "01:02:03 PM" },
		{ "%s", "1700000000" }, { "%z", "+0130" }, { "%z", "-08:00" }, { "%z", "Z" }, { "%z", "+5" }, { "%Z", "UTC" }, { "%A", "monday" },
		{ "%B", "MARCH" }, { "%b", "sept" }, { "%h %d", "Dec 25" }, { "%n%d%t", "  \n 7  " }, { "%e", "  7" }, { "%k", "  7" }, { "%l", "  7" },
		{ "%Od", "07" }, { "%c", "Mon Mar 18 01:02:03 2024" }, { "%x %X", "03/18/24 01:02:03" }, { "%4Y", "2024" }, { "%d%%", "5%" }, { "%u", "0" },
		{ "%u", "7" }, { "%w", "7" }, { "%g %V", "24 5" }, { "%Y", "12345" }, { "%m", "13" }, { "%H", "24" }, { "%d", "0" }, { "%j", "0" }, { "%d", "32" },
		{ "%Y%m%d%H%M%S", "20240318010203" }, { "%Y-%m-%dT%H:%M:%S%z", "2024-03-18T01:02:03+0200" }, { "%a", "Mo" }, { "%i", "1" }, { "%", "" },
		{ "%_d", " 5" }, { "%-d", "5" }, { "%0e", "05" }, { "%^a", "MON" }, { "%Y %j", "2024 0" },
		{ "%d/%b/%Y:%H:%M:%S %z", "10/Oct/2000:13:55:36 -0700" }, { "%a, %d %b %Y %H:%M:%S GMT", "Sun, 06 Nov 1994 08:49:37 GMT" },
		{ "%A, %d-%b-%y %H:%M:%S", "Sunday, 06-Nov-94 08:49:37" }, { "%Y %V %u", "2024 1 1" }, { "%C %y", "19 70" }, { "%EC%Ey", "2024" },
		{ "%m/%Y", "2/2024" }, { "%U %Y %A", "9 2025 friday" }, { "%W %w", "5 2" },
	};
	for (unsigned i = 0; i < sizeof c / sizeof *c; i++) {
		struct tm t = { 0 };
		t.tm_year = 1, t.tm_wday = 9, t.tm_yday = 999, t.tm_isdst = 5;
		char *r = strptime(c[i][1], c[i][0], &t);
		printf("%s|%s: ", c[i][0], c[i][1]);
		if (!r) puts("NULL");
		else printf("[%s] %d-%d-%d %d:%d:%d w%d y%d d%d o%ld\n", r, t.tm_year, t.tm_mon, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec, t.tm_wday, t.tm_yday, t.tm_isdst, (long)t.tm_gmtoff);
	}
	// Every day of some years, by its week: the date that comes back is the one that was written.
	int wrong = 0;
	for (int y = 1969; y < 2045; y++) for (int day = 0; day < 365; day += 1 + y % 3) {
		struct tm t = { .tm_year = y - 1900, .tm_mday = 1 + day }, u = { 0 }, v = { 0 }, x = { 0 };
		time_t at = timegm(&t);
		char s[64];
		gmtime_r(&at, &t);
		strftime(s, sizeof s, "%Y %U %w", &t);
		strptime(s, "%Y %U %w", &u);
		strftime(s, sizeof s, "%a %W %Y", &t);
		strptime(s, "%a %W %Y", &v);
		strftime(s, sizeof s, "%j/%Y", &t);
		strptime(s, "%j/%Y", &x);
		wrong += u.tm_mon != t.tm_mon || u.tm_mday != t.tm_mday || u.tm_yday != t.tm_yday;
		wrong += v.tm_mon != t.tm_mon || v.tm_mday != t.tm_mday || v.tm_yday != t.tm_yday;
		wrong += x.tm_mon != t.tm_mon || x.tm_mday != t.tm_mday || x.tm_wday != t.tm_wday;
	}
	printf("wrong days %d\n", wrong);

	struct tm t;
	time_t zero = 0;
	char b[300];
	wchar_t w[300];
	gmtime_r(&zero, &t);
	printf("%s", t.tm_zone);
	timegm(&t);
	printf(" %s %s\n", t.tm_zone, localtime(&zero)->tm_zone);
	static const char *f[] = { "%a, %d %b %Y %H:%M:%S %Z", "%10d|%-5d|%_10Y|%010m|%^10a|%5%|%3n|%4t|", "%10e|%_H|%-H|%s|%012F|%12F|%12T|%-12D|%012A|%^B|%#b|%_5j|%05S|%-m",
		"%6C|%8G|%3u|%7y|%5U|%4V|%20c|%_3I|%-I|%8p|%#p|%z|%5Z" };
	for (int i = 0; i < 4; i++) {
		size_t n = strftime(b, sizeof b, f[i], &t);
		printf("%zu %s\n", n, b);
		wchar_t wide[200];
		mbstowcs(wide, f[i], 200);
		n = wcsftime(w, 300, wide, &t);
		printf("%zu %ls\n", n, w);
	}
	t.tm_year = 10000;
	strftime(b, sizeof b, "%Y %C %y %F %G", &t);
	puts(b);
	return 0;
}
