// A threaded interpreter asks for memory that may be written and executed, keeps only data there, and its output is piped.
// flags: -D_WASI_EMULATED_MMAN
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

int main(void) {
    dup2(1, 2); // as `2>&1 | cmp` has it
    char *p = mmap(0, 65536, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    fprintf(stderr, "mapped: %d\n", p != MAP_FAILED);
    strcpy(p, "data");
    fprintf(stderr, "%s\n", p);
    return 0;
}
