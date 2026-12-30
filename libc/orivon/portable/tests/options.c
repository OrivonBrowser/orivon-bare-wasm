// flags: -pthread
// The options <unistd.h> names, each with a use of what it names, and sysconf saying the same.
// covers: f:aio_return f:aio_suspend f:fdatasync f:fsync f:ftruncate f:mmap f:mq_receive f:mq_send f:sem_post f:sem_wait f:setpgid f:sysconf
// covers: f:waitpid
#include <aio.h>
#include <fcntl.h>
#include <mqueue.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define NAMED(option, sc) printf(#option " %ld, sysconf %d\n", (long)option, sysconf(sc) > 0)

int main(void) {
#if !defined(_POSIX_SPAWN) || !defined(_POSIX_SEMAPHORES) || !defined(_POSIX_SHARED_MEMORY_OBJECTS) || !defined(_POSIX_MESSAGE_PASSING)
#error an option is missing
#endif
    NAMED(_POSIX_SPAWN, _SC_SPAWN);
    NAMED(_POSIX_SEMAPHORES, _SC_SEMAPHORES);
    NAMED(_POSIX_SHARED_MEMORY_OBJECTS, _SC_SHARED_MEMORY_OBJECTS);
    NAMED(_POSIX_MESSAGE_PASSING, _SC_MESSAGE_PASSING);
    NAMED(_POSIX_ASYNCHRONOUS_IO, _SC_ASYNCHRONOUS_IO);
    NAMED(_POSIX_SYNCHRONIZED_IO, _SC_SYNCHRONIZED_IO);
    NAMED(_POSIX_THREADS, _SC_THREADS);
    printf("job control %d, saved ids %d, shell %d, shm %d\n", _POSIX_JOB_CONTROL, _POSIX_SAVED_IDS, _POSIX_SHELL, _XOPEN_SHM);

    int fd = open("options.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
    static char text[] = "abc";
    struct aiocb write_it = { .aio_fildes = fd, .aio_buf = text, .aio_nbytes = 3 };
    const struct aiocb *list[1] = { &write_it };
    int started = aio_write(&write_it);
    if (started == 0) aio_suspend(list, 1, 0);
    printf("aio %d %zd\n", started, aio_return(&write_it));
    printf("sync %d %d\n", fdatasync(fd), fsync(fd));
    sem_t *named = sem_open("/orivon-options", O_CREAT, 0600, 1);
    printf("sem %d\n", named != SEM_FAILED && sem_wait(named) == 0 && sem_post(named) == 0);
    sem_unlink("/orivon-options");
    int shared = shm_open("/orivon-options", O_CREAT | O_RDWR, 0600);
    printf("shm %d\n", shared >= 0 && ftruncate(shared, 4096) == 0 && mmap(0, 4096, PROT_WRITE, MAP_SHARED, shared, 0) != MAP_FAILED);
    shm_unlink("/orivon-options");
    struct mq_attr room = { .mq_maxmsg = 4, .mq_msgsize = 16 };
    mqd_t queue = mq_open("/orivon-options", O_CREAT | O_RDWR, 0600, &room);
    char got[16];
    printf("mq %d\n", queue != (mqd_t)-1 && mq_send(queue, "x", 1, 0) == 0 && mq_receive(queue, got, sizeof got, 0) == 1);
    mq_unlink("/orivon-options");
    pid_t pid;
    char *argv[] = { "sh", "-c", "exit 3", 0 };
    extern char **environ;
    int status = -1, spawned = posix_spawn(&pid, "/bin/sh", 0, 0, argv, environ);
    if (spawned == 0) waitpid(pid, &status, 0);
    printf("spawn %d %d\n", spawned, WIFEXITED(status) ? WEXITSTATUS(status) : -1);
    printf("group %d\n", setpgid(0, 0) == 0 || getpgrp() == getpid());
    unlink("options.tmp");
    return 0;
}
