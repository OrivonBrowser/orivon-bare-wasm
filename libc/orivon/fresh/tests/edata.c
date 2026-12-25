// What a program that keeps static strings by reference asks: is this pointer below the zeroed data and the heap?
#include <stdio.h>
#include <stdlib.h>

extern char etext, edata;
static char zeroed[4096];
static char filled[] = "set at build time";

int main(void) {
    char local[8] = "x";
    char *heap = malloc(16);
    printf("etext before edata: %d\n", &etext < &edata);
    printf("initialised data before edata: %d\n", filled < &edata);
    printf("zeroed data from edata on: %d\n", zeroed >= &edata);
    printf("heap outside: %d\n", !(heap > &etext && heap < &edata));
    printf("stack outside: %d\n", !(local > &etext && local < &edata));
    free(heap);
    return 0;
}
