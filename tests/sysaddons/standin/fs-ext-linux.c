// STAND-IN for fs-native-extensions' src/linux.c, until the C library has F_OFD_SETLK, fallocate, extended attributes and syscall().
// Linked only when asked for, in place of that file. Every lock succeeds and holds nothing; the rest answers that it is not there.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <uv.h>

#include "src/platform.h"

static void
standin(void) {
  static bool said = false;
  if (said) return;
  said = true;
  fputs("STAND-IN: fs-ext-lock\n", stderr);
}

int
fs_ext__try_lock(uv_os_fd_t fd, uint64_t offset, size_t length, fs_ext_lock_type_t type) {
  standin();
  return 0;
}

int
fs_ext__wait_for_lock(uv_os_fd_t fd, uint64_t offset, size_t length, fs_ext_lock_type_t type) {
  standin();
  return 0;
}

int
fs_ext__unlock(uv_os_fd_t fd, uint64_t offset, size_t length) {
  standin();
  return 0;
}

int
fs_ext__trim(uv_os_fd_t fd, uint64_t offset, size_t length) {
  return UV_ENOSYS;
}

int
fs_ext__swap(const char *from, const char *to) {
  return UV_ENOSYS;
}

int
fs_ext__get_attr(uv_os_fd_t fd, const char *name, uv_buf_t *value) {
  return UV_ENOSYS;
}

int
fs_ext__set_attr(uv_os_fd_t fd, const char *name, const uv_buf_t *value) {
  return UV_ENOSYS;
}

int
fs_ext__remove_attr(uv_os_fd_t fd, const char *name) {
  return UV_ENOSYS;
}

int
fs_ext__list_attrs(uv_os_fd_t fd, char **names, size_t *length) {
  return UV_ENOSYS;
}
