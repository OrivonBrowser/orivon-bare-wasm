/* A detached program starts in a session of its own; one that is not stays in its parent's. */
#include <unistd.h>
#include "check.h"

static int64_t status = -1;
static void on_exit_(uv_process_t* p, int64_t code, int signal) { status = code; uv_close((uv_handle_t*) p, NULL); }

static int64_t run(unsigned int flags) {
  char path[256];
  size_t n = sizeof(path);
  uv_process_t process;
  uv_process_options_t options = {0};
  char* args[] = {path, "child", NULL};

  OK(uv_exepath(path, &n));
  options.file = path;
  options.args = args;
  options.flags = flags;
  options.exit_cb = on_exit_;
  status = -1;
  int r = uv_spawn(uv_default_loop(), &process, &options);
  if (r != 0) { uv_close((uv_handle_t*) &process, NULL); uv_run(uv_default_loop(), UV_RUN_DEFAULT); return r; }
  uv_run(uv_default_loop(), UV_RUN_DEFAULT);
  return status;
}

int main(int argc, char** argv) {
  if (argc > 1) return getsid(0) == getpid() ? 7 : 3;
  int64_t detached = run(UV_PROCESS_DETACHED), plain = run(0);
  printf("detached child %lld, plain child %lld\n", (long long) detached, (long long) plain);
  CHECK(detached == 7);
  CHECK(plain == 3);
  return VERDICT();
}
