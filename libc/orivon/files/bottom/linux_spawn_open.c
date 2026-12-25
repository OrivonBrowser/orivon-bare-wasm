// posix_spawn_file_actions_addopen() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <spawn.h>
#include "linux_numbers.h"

int __orivon_posix_spawn_file_actions_addopen(posix_spawn_file_actions_t *restrict actions, int fd, const char *restrict path, int flags, mode_t mode) {
  return posix_spawn_file_actions_addopen(actions, fd, path, wire_flags(flags), mode);
}
