// A program that takes its Linux path where it would take one of WASI's is built with -U__wasi__, and keeps the headers.
// wasm: -U__wasi__
// covers: f:pipe f:stat f:write
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <signal.h>
#include <poll.h>
#include <time.h>
#include <pthread.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/ioctl.h>
#include <sys/wait.h>

int main(void) {
    struct stat st;
    printf("stat: %d\n", stat(".", &st) == 0 && S_ISDIR(st.st_mode));
    printf("pipe: %d\n", ({ int p[2]; pipe(p) == 0 && write(p[1], "a", 1) == 1; }));
    return 0;
}
