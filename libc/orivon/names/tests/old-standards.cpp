// Headers included by a program built as C++98, as older programs and libraries are.
// flags: -std=gnu++98
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main() {
    FILE *f = fopen("not-there", "r");
    printf("fopen %d %s\n", f == 0, errno == ENOENT ? "ENOENT" : "other");
    errno = 0;
    int closed = close(-1);
    printf("close %d %d\n", closed, errno == EBADF);
    return 0;
}
