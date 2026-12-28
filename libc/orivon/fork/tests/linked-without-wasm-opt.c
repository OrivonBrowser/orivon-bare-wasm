// build: fork
// build-env: WASIXCC_RUN_WASM_OPT=no
// A program built with fork is rewritten as it links, whatever the environment says of wasm-opt: setjmp and fork work.
#include <setjmp.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static jmp_buf back;

int main(void) {
    if (setjmp(back) == 0) {
        puts("first");
        longjmp(back, 7);
    }
    puts("jumped back");
    fflush(stdout);
    int status = 0;
    pid_t pid = fork();
    if (pid == 0) _exit(5);
    waitpid(pid, &status, 0);
    printf("child %d\n", WEXITSTATUS(status));
    return 0;
}
