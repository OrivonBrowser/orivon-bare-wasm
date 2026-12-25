/* A priority that is set is the one that is read back, and raising it again is refused as to any ordinary user. */
#include "check.h"

int main(void) {
  int p = 99;
  uv_thread_t self = uv_thread_self();

  CHECK(uv_os_getpriority(0, NULL) == UV_EINVAL);
  OK(uv_os_getpriority(0, &p));
  CHECK(p == 0);
  OK(uv_thread_getpriority(self, &p));
  CHECK(p == 0);
  OK(uv_thread_setpriority(self, UV_THREAD_PRIORITY_LOWEST));
  OK(uv_thread_getpriority(self, &p));
  CHECK(p == 4);
  OK(uv_os_setpriority(0, UV_PRIORITY_BELOW_NORMAL));
  OK(uv_os_getpriority(uv_os_getpid(), &p));
  CHECK(p == UV_PRIORITY_BELOW_NORMAL);
  CHECK(uv_os_setpriority(0, UV_PRIORITY_NORMAL) == UV_EACCES);
  CHECK(uv_os_getpriority(12345, &p) == UV_ESRCH);
  return VERDICT();
}
