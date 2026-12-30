// What a program that watches the one that started it does: ask with signal 0 whether it is still there.
// build: fork
// covers: f:kill
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>

int main(void) {
    printf("parent there: %d\n", kill(getppid(), 0) == 0);
    fflush(stdout);
    pid_t child = fork();
    if (child == 0) {
        printf("child's parent there: %d\n", kill(getppid(), 0) == 0);
        return 0;
    }
    waitpid(child, 0, 0);
    return 0;
}
