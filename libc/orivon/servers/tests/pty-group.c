// covers: f:openpty f:grantpt
// A new pseudo terminal belongs to whoever opened it, in the group tty, and may be given that owner and group again: what an ssh
// server does before it starts a session.
// linux: no, a sandbox without devpts mounted as a system mounts it (gid=5,mode=620)
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void) {
	int m = posix_openpt(O_RDWR | O_NOCTTY);
	if (m < 0 || grantpt(m) || unlockpt(m)) { perror("ptmx"); return 1; }
	char name[64];
	snprintf(name, sizeof name, "%s", ptsname(m));
	struct group *tty = getgrnam("tty");
	if (!tty) return 1;
	gid_t gid = tty->gr_gid;
	struct stat by_path, by_fd;
	if (stat(name, &by_path)) { perror("stat"); return 1; }
	printf("owner is the opener: %d\n", by_path.st_uid == getuid());
	printf("group is tty: %d\n", by_path.st_gid == gid);
	printf("mode: %o\n", by_path.st_mode & 0777);
	printf("chown to the same: %d\n", chown(name, getuid(), gid));
	int s = open(name, O_RDWR | O_NOCTTY);
	if (s < 0 || fstat(s, &by_fd)) { perror("slave"); return 1; }
	printf("fstat agrees: %d\n", by_fd.st_uid == by_path.st_uid && by_fd.st_gid == by_path.st_gid && by_fd.st_mode == by_path.st_mode);
	printf("fchown to the same: %d\n", fchown(s, -1, gid));
	printf("chmod: %d\n", chmod(name, 0600));
	stat(name, &by_path);
	printf("mode after: %o\n", by_path.st_mode & 0777);
	int r = chown(name, 0, 0), why = errno;
	printf("to another owner: %d %d\n", r, why == EPERM);
	return 0;
}
