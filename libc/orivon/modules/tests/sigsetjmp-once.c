// sigsetjmp names its buffer once: a program that pushes onto its own stack of buffers in the argument pushes one.
// covers: f:siglongjmp
#include <setjmp.h>
#include <stdio.h>

static sigjmp_buf stack[8];
static int top, pushes;
static sigjmp_buf *push(void) { pushes++; return &stack[top++]; }

int main(void) {
    volatile int caught = 0;
    for (int i = 0; i < 100; i++) {
        if (!sigsetjmp(*push(), i & 1)) siglongjmp(stack[top - 1], 1);
        else caught++;
        top--;
    }
    printf("caught %d pushes %d top %d\n", caught, pushes, top);
    return 0;
}
