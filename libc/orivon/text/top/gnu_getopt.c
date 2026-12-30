// glibc's getopt: options are found after operands too, which are moved past them (not with "+", "-" or POSIXLY_CORRECT).
#define _GNU_SOURCE
#include <getopt.h>

int getopt(int argc, char *const argv[], const char *optstring)
{
	return getopt_long(argc, argv, optstring, 0, 0);
}
