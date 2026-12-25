/* Memory and uptime are what sysinfo() says. */
#include <sys/sysinfo.h>
#include "check.h"

int main(void) {
  struct sysinfo info;
  uint64_t total = uv_get_total_memory(), free = uv_get_free_memory(), available = uv_get_available_memory();
  double up = 0;

  CHECK(sysinfo(&info) == 0);
  CHECK(total == (uint64_t) info.totalram * info.mem_unit && total > 0);
  CHECK(free > 0 && free <= total);
  CHECK(available > 0 && available <= total);
  CHECK(uv_get_constrained_memory() == 0);
  OK(uv_uptime(&up));
  CHECK(up >= 1);
  printf("total %llu free %llu available %llu uptime %.0f\n", (unsigned long long) total, (unsigned long long) free,
         (unsigned long long) available, up);
  return VERDICT();
}
