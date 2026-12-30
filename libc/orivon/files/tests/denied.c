// What only root may do: an ordinary user is told so, and a program carries on.
// build: eh
// covers: f:chroot f:mount f:open_by_handle_at f:swapon f:umount2
#define _GNU_SOURCE
#include "errname.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/acct.h>
#include <sys/mount.h>
#include <sys/quota.h>
#include <sys/swap.h>
#include <unistd.h>

static const char *err(long result) { return result < 0 ? errname(errno) : "ok"; }

int main(void) {
  chdir("/tmp");
  printf("chroot %s\n", err(chroot("/tmp")));
  printf("chroot missing %s\n", err(chroot("/tmp/none")));
  printf("mount %s\n", err(mount("none", "/tmp", "tmpfs", 0, 0)));
  printf("umount %s\n", err(umount("/tmp")));
  printf("umount2 %s\n", err(umount2("/tmp", MNT_DETACH)));
  printf("umount2 bad %s\n", err(umount2("/tmp", 0x100)));
  printf("swapon %s\n", err(swapon("/tmp/none", 0)));
  printf("swapoff %s\n", err(swapoff("/tmp/none")));
  printf("acct %s\n", err(acct(0)));
  printf("handle %s\n", err(open_by_handle_at(AT_FDCWD, &(struct file_handle){0}, O_RDONLY)) );
  return 0;
}
