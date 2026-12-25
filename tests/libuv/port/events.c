/* File events: a watched folder tells what is made, written and removed in it, and a watched file what is written to it. */
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include "check.h"

static int renames, changes, in_file;
static char named[64];

static void on_folder(uv_fs_event_t* h, const char* name, int events, int status) {
  if (status != 0 || name == NULL || strcmp(name, "a") != 0) return;
  snprintf(named, sizeof(named), "%s", name);
  renames += !!(events & UV_RENAME);
  changes += !!(events & UV_CHANGE);
}

static void on_file(uv_fs_event_t* h, const char* name, int events, int status) {
  if (status == 0 && (events & UV_CHANGE) && strcmp(name, "f") == 0) in_file++;
}

static void late(uv_timer_t* t) { uv_stop(t->loop); }

static void turn(uv_loop_t* loop) {
  uv_timer_t timer;
  uv_timer_init(loop, &timer);
  uv_timer_start(&timer, late, 100, 0);
  uv_run(loop, UV_RUN_DEFAULT);
  uv_close((uv_handle_t*) &timer, NULL);
  uv_run(loop, UV_RUN_NOWAIT);
}

static void put(const char* path) {
  int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0644);
  CHECK(fd >= 0 && write(fd, "x", 1) == 1);
  close(fd);
}

int main(void) {
  uv_loop_t* loop = uv_default_loop();
  uv_fs_event_t folder, file, none;
  char path[512];
  size_t n = sizeof(path);

  mkdir("/tmp", 0755);
  mkdir("/tmp/watched", 0755);
  put("/tmp/f");
  OK(uv_fs_event_init(loop, &folder));
  OK(uv_fs_event_start(&folder, on_folder, "/tmp/watched", 0));
  OK(uv_fs_event_getpath(&folder, path, &n));
  CHECK(strcmp(path, "/tmp/watched") == 0);
  OK(uv_fs_event_init(loop, &file));
  OK(uv_fs_event_start(&file, on_file, "/tmp/f", 0));
  OK(uv_fs_event_init(loop, &none));
  CHECK(uv_fs_event_start(&none, on_file, "/tmp/not-there", 0) == UV_ENOENT);

  put("/tmp/watched/a");
  turn(loop);
  CHECK(renames >= 1 && changes >= 1 && strcmp(named, "a") == 0);
  renames = 0;
  unlink("/tmp/watched/a");
  put("/tmp/f");
  turn(loop);
  CHECK(renames >= 1 && in_file >= 1);
  OK(uv_fs_event_stop(&folder));
  renames = 0;
  put("/tmp/watched/a");
  turn(loop);
  CHECK(renames == 0);

  uv_close((uv_handle_t*) &folder, NULL);
  uv_close((uv_handle_t*) &file, NULL);
  uv_close((uv_handle_t*) &none, NULL);
  uv_run(loop, UV_RUN_DEFAULT);
  OK(uv_loop_close(loop));
  return VERDICT();
}
