// What a program that includes glibc's <fpu_control.h> does: read the control word, ask for double precision where the
// processor has a choice, and put the word back.
#include <fpu_control.h>
#include <stdio.h>

int main(void) {
    fpu_control_t before, now;
    _FPU_GETCW(before);
#if defined(_FPU_EXTENDED) && defined(_FPU_DOUBLE)
    now = (before & ~_FPU_EXTENDED) | _FPU_DOUBLE;
    _FPU_SETCW(now);
#endif
    volatile double third = 1.0 / 3.0;
    printf("third * 3 == 1: %d\n", third * 3.0 == 1.0);
    _FPU_SETCW(before);
    _FPU_GETCW(now);
    printf("put back: %d\n", now == before);
    return 0;
}
