// posix_spawn and posix_spawnp of a program that is not there: ENOENT, returned and left in errno, for a bare name as
// for a path, with the attributes a process launcher sets.
#include <errno.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>

extern char **environ;

static void try(const char *what, const char *name, int search, int flags) {
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    sigset_t all, none;
    sigfillset(&all);
    sigemptyset(&none);
    posix_spawnattr_setsigdefault(&attr, &all);
    posix_spawnattr_setsigmask(&attr, &none);
    posix_spawnattr_setflags(&attr, flags);
    char *argv[] = { (char *)name, 0 };
    pid_t pid;
    errno = 0;
    int error = (search ? posix_spawnp : posix_spawn)(&pid, name, 0, &attr, argv, environ);
    printf("%s: ENOENT %d, errno %d\n", what, error == ENOENT, errno == ENOENT);
    posix_spawnattr_destroy(&attr);
}

int main(void) {
    // A folder of PATH this user cannot read would answer EACCES, on Linux too.
    setenv("PATH", "/usr/bin:/bin", 1);
    try("bare", "orivon-nothing-here", 0, 0);
    try("bare, searched", "orivon-nothing-here", 1, 0);
    try("path", "/orivon/nothing", 0, 0);
    try("searched path", "/orivon/nothing", 1, 0);
    try("attributes", "orivon-nothing-here", 1, POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSID);
    return 0;
}
