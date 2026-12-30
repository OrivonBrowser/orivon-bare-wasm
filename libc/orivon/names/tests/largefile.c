// fseeko and ftello in a program that asks only for large files, as builds for 32-bit Linux do.
// flags: -std=c99 -D_LARGEFILE_SOURCE -D_FILE_OFFSET_BITS=64 -Werror=implicit-function-declaration
// covers: f:fgetc f:fseeko
#include <stdio.h>

int main(void) {
    FILE *f = tmpfile();
    off_t where;
    fputs("abcdef", f);
    printf("seek %d\n", fseeko(f, 2, SEEK_SET));
    where = ftello(f);
    printf("at %d reads %c\n", (int)where, fgetc(f));
    return 0;
}
