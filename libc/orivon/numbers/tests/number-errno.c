// covers: f:strtod f:strtof f:strtold f:strtol f:strtoll f:strtoul f:strtoull f:strtoimax f:strtoumax f:atof f:atoi f:sscanf f:wcstod f:wcstol
// Text with no number in it: Linux says so by the end pointer alone and leaves errno as it was; only a bad base or a number
// out of range sets it.
#define _GNU_SOURCE
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

int main(void) {
	const char *in[] = { "xj", "", " ", "-", "+", ".", "e5", "-x", "0x", "0xg", "inf", "nan", "in", "1e", "  7z", "08", "x10" };
	for (unsigned i = 0; i < sizeof in / sizeof *in; i++) {
		char *end;
		errno = 0; double d = strtod(in[i], &end);
		printf("strtod '%s' %g end %d errno %d\n", in[i], d, (int)(end - in[i]), errno);
		errno = 0; long l = strtol(in[i], &end, 0);
		printf("strtol '%s' %ld end %d errno %d\n", in[i], l, (int)(end - in[i]), errno);
		errno = 0; unsigned long u = strtoul(in[i], &end, 16);
		printf("strtoul16 '%s' %lu end %d errno %d\n", in[i], u, (int)(end - in[i]), errno);
	}
	char *end;
	errno = 0; printf("strtof %g %d\n", strtof("abc", &end), errno);
	errno = 0; long double ld = strtold("abc", &end); printf("strtold %Lg %d\n", ld, errno);
	errno = 0; long long ll = strtoll("abc", &end, 10); printf("strtoll %lld %d\n", ll, errno);
	errno = 0; unsigned long long ull = strtoull("abc", &end, 10); printf("strtoull %llu %d\n", ull, errno);
	errno = 0; intmax_t im = strtoimax("abc", &end, 10); printf("strtoimax %jd %d\n", im, errno);
	errno = 0; uintmax_t um = strtoumax("abc", &end, 10); printf("strtoumax %ju %d\n", um, errno);
	wchar_t *wend;
	errno = 0; double wd = wcstod(L"abc", &wend); printf("wcstod %g %d\n", wd, errno);
	errno = 0; long wl = wcstol(L"abc", &wend, 10); printf("wcstol %ld %d\n", wl, errno);
	errno = 0; long b = strtol("5", &end, 1); printf("base 1: %ld errno %s\n", b, errno == EINVAL ? "EINVAL" : "other");
	errno = 0; b = strtol("5", &end, 37); printf("base 37: %ld errno %s\n", b, errno == EINVAL ? "EINVAL" : "other");
	errno = 0; int x = atoi("abc"); printf("atoi %d %d\n", x, errno);
	errno = 0; double a = atof("abc"); printf("atof %g %d\n", a, errno);
	double y = -1; errno = 0; int n = sscanf("abc", "%lf", &y); printf("sscanf lf %d %g %d\n", n, y, errno);
	int z = -1; errno = 0; n = sscanf("abc", "%d", &z); printf("sscanf d %d %d %d\n", n, z, errno);
	errno = 0; double d = strtod("1e999999", &end); printf("too big: %g %s\n", d, errno == ERANGE ? "ERANGE" : "other");
	errno = 0; long long l = strtoll("99999999999999999999", &end, 10); printf("too big: %lld %s\n", l, errno == ERANGE ? "ERANGE" : "other");
	return 0;
}
