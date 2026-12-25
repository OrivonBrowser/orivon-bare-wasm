// An older C++ program, built as C++ 98, includes <errno.h> and reads errno after a call that fails.
// flags: -std=gnu++98
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <pthread.h>

static void *other(void *) {
    errno = 0;
    open("/none/such", O_RDONLY);
    printf("thread: %d\n", errno == ENOENT);
    return 0;
}

int main() {
    pthread_t t;
    errno = EINVAL;
    pthread_create(&t, 0, other, 0);
    pthread_join(t, 0);
    printf("main keeps its own: %d\n", errno == EINVAL);
    return 0;
}
