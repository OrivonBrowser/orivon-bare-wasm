// A TZ that names a summer time and no dates for it, such as PST8PDT: the dates are those of the United States.
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static void at(int month, int day)
{
	struct tm tm = {0};
	tm.tm_year = 126, tm.tm_mon = month, tm.tm_mday = day, tm.tm_hour = 12;
	time_t t = timegm(&tm);
	struct tm *l = localtime(&t);
	printf("%d-%d isdst=%d off=%ld %s\n", month + 1, day, l->tm_isdst, (long)l->tm_gmtoff, l->tm_zone);
}

int main(void)
{
	const char *zones[] = { "PST8PDT", "EST5EDT", "AAA3BBB", "AAA-2BBB-4" };
	for (int z = 0; z < 4; z++) {
		setenv("TZ", zones[z], 1);
		tzset();
		printf("%s timezone=%ld daylight=%d\n", zones[z], (long)timezone, daylight != 0);
		at(0, 15), at(2, 1), at(2, 20), at(6, 15), at(9, 25), at(11, 15);
	}
	return 0;
}
