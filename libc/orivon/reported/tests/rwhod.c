// The packet of rwhod, as xload and rwho include it.
#include <protocols/rwhod.h>
#include <stddef.h>
#include <stdio.h>
int main(void) {
  struct whod w;
  printf("%d %d %d %d\n", (int)sizeof w, (int)sizeof(struct whoent), (int)sizeof(struct outmp), (int)(sizeof w.wd_we / sizeof *w.wd_we));
  printf("%d %d %d %d %d %d %d\n", (int)offsetof(struct whod, wd_type), (int)offsetof(struct whod, wd_sendtime), (int)offsetof(struct whod, wd_recvtime), (int)offsetof(struct whod, wd_hostname), (int)offsetof(struct whod, wd_loadav), (int)offsetof(struct whod, wd_boottime), (int)offsetof(struct whod, wd_we));
  printf("%d %d %d %s\n", (int)offsetof(struct whoent, we_idle), WHODVERSION, WHODTYPE_STATUS, _PATH_RWHODIR);
  return 0;
}
