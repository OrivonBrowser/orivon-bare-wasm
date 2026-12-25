// The 64-bit names glibc declares for a program that asks for them, which configure finds by linking.
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <unistd.h>

int main(void) {
    char a[] = "aXXXXXX", b[] = "bXXXXXX";
    struct rlimit64 limit;
    int one = mkstemp64(a), two = mkostemp64(b, O_APPEND);
    printf("temp %d %d\n", one >= 0, two >= 0);
    printf("lock %d\n", lockf64(one, F_TLOCK, 0));
    int got = getrlimit64(RLIMIT_NOFILE, &limit);
    printf("limit %d %d\n", got, limit.rlim_cur > 0);
    unlink(a);
    unlink(b);
    return 0;
}
