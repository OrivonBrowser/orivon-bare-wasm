// <stdlib.h> alone brings the types of <sys/types.h>, as glibc's does for a program that asks for more than ISO C; strict C has none of them.
#define _GNU_SOURCE
#include <stdlib.h>

/* A program that declares them itself goes on being right. */
typedef unsigned int uint;
typedef unsigned short ushort;
typedef unsigned long ulong;

static uint a = 1;
static ushort b = 2;
static ulong c = 3;
static u_char d = 4;
static u_int8_t e = 5;
static u_int32_t f = 6;
static ssize_t g = -7;
static off_t h = 8;
static pid_t i = 9;
static key_t j = 10;
static caddr_t k = "k";
static quad_t l = 11;

#include <stdio.h>
int main(void)
{
	printf("%u %u %lu %u %u %u %zd %lld %d %d %s %lld\n", a, b, c, d, e, f, g, (long long)h, (int)i, (int)j, k, (long long)l);
	printf("%zu %zu %zu %d\n", sizeof(uint), sizeof(ushort), sizeof(u_int64_t), sizeof(ulong) == sizeof(long));
	fd_set set;
	FD_ZERO(&set);
	FD_SET(3, &set);
	printf("%d %d\n", !!FD_ISSET(3, &set), !!FD_ISSET(4, &set));
	return 0;
}
