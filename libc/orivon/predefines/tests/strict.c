// flags: -std=c99
// A strict dialect leaves `linux` and `unix` to the program.
#if !defined(__linux__) || !defined(__unix__)
#error the reserved names are defined in every dialect
#endif
#include <stdio.h>

int main(void) {
    int linux = 1, unix = 2;
    printf("linux %d unix %d\n", linux, unix);
    return 0;
}
