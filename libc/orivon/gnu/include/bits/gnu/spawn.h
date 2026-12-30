/* What glibc's <spawn.h> has beyond musl's. */
#include <sched.h>
int posix_spawn_file_actions_addclosefrom_np(posix_spawn_file_actions_t *, int);
