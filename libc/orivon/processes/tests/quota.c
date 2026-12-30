// quotactl: what an ordinary user is told.
// covers: f:quotactl
#include "common.h"
#include <sys/quota.h>

int main(void) {
  SAY("quotactl bad type", quotactl(QCMD(Q_QUOTAON, 99), "/dev/nothing", 0, (caddr_t)"f"));
  return 0;
}
