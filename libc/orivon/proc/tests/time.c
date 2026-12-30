// covers: f:access f:ctime f:mktime
#include <stdio.h>

#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>

static void show(const char *zone, time_t t)
{
	char out[128];
	struct tm tm;
	setenv("TZ", zone, 1);
	tzset();
	localtime_r(&t, &tm);
	strftime(out, sizeof out, "%F %T %Z %z", &tm);
	printf("%-32s %s dst=%d gmtoff=%ld back=%d\n", zone, out, tm.tm_isdst, (long)tm.tm_gmtoff, mktime(&tm) == t);
}

int main(void)
{
	time_t jan = 1736942400, jul = 1752580800; /* 2025-01-15 and 2025-07-15, noon UTC */
	const char *zones[] = {"UTC", "Europe/Rome", "Europe/London", "America/New_York", "America/Los_Angeles", "Asia/Tokyo",
		"Asia/Kolkata", "Australia/Sydney", "America/Sao_Paulo", "Africa/Cairo", "Asia/Kathmandu", "Pacific/Chatham", ":Europe/Rome",
		"CET-1CEST,M3.5.0,M10.5.0/3", "EST5EDT,M3.2.0,M11.1.0", "<+0545>-5:45"};
	for (int i = 0; i < sizeof zones / sizeof *zones; i++) {
		show(zones[i], jan);
		show(zones[i], jul);
	}
	/* a zone that is not there is UTC */
	const char *none[] = {"No/Such_Zone", ""};
	for (int i = 0; i < 2; i++) {
		struct tm utc;
		setenv("TZ", none[i], 1);
		tzset();
		localtime_r(&jan, &utc);
		printf("none %d:%d gmtoff=%ld dst=%d\n", utc.tm_hour, utc.tm_min, (long)utc.tm_gmtoff, utc.tm_isdst);
	}
	/* the switch to summer time, by the second */
	show("Europe/Rome", 1743296399);
	show("Europe/Rome", 1743296400);
	show("Europe/Rome", 2000000000);
	show("America/New_York", 0);
	setenv("TZ", "Europe/Rome", 1);
	tzset();
	struct tm tm = {.tm_year = 125, .tm_mon = 2, .tm_mday = 30, .tm_hour = 2, .tm_min = 30, .tm_isdst = -1};
	time_t t = mktime(&tm);
	printf("gap %lld %02d:%02d\n", (long long)t, tm.tm_hour, tm.tm_min);
	printf("tzname %s %s daylight %d timezone %ld\n", tzname[0], tzname[1], daylight != 0, timezone);
	printf("ctime %s", ctime(&jan));
	const char *const given[][2] = {{"2025-07-15 14:00:00", "%F %T"}, {"1752580800", "%s"}, {"+0200", "%z"}, {"-05:30", "%z"}, {"Z", "%z"}};
	for (int i = 0; i < 5; i++) {
		struct tm got = {0};
		char *end = strptime(given[i][0], given[i][1], &got);
		printf("strptime %s: %d %d-%d-%d %d gmtoff %ld\n", given[i][1], end && !*end, got.tm_year, got.tm_mon, got.tm_mday, got.tm_hour, (long)got.tm_gmtoff);
	}
	/* with no TZ the computer's own zone, the same as naming its file */
	struct tm local, named;
	unsetenv("TZ");
	localtime_r(&jul, &local);
	setenv("TZ", ":/etc/localtime", 1);
	localtime_r(&jul, &named);
	printf("own zone agrees %d\n", local.tm_hour == named.tm_hour && local.tm_gmtoff == named.tm_gmtoff);
	printf("zone file %d\n", access("/usr/share/zoneinfo/Europe/Rome", R_OK) == 0);
	int fd = open("/usr/share/zoneinfo/Europe/Rome", O_RDONLY);
	char magic[5] = {0};
	read(fd, magic, 4);
	printf("magic %s\n", magic);
	return 0;
}
