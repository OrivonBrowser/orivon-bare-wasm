// covers: f:unlink f:unlinkat f:rename f:rmdir f:remove
// build: eh
// A file that is there and not the program's to take away is kept, with an errno that says so: `rm -f` takes ENOENT for done.
#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

static void kept(const char *what, const char *path, int r) {
	int why = errno;
	struct stat s;
	printf("%s %s: %d %s, still there %d\n", what, path, r, r == 0 ? "done" : why == EACCES || why == EROFS || why == EPERM ? "kept" : why == ENOENT ? "ENOENT" : "other", stat(path, &s) == 0);
}

int main(void) {
	const char *files[] = { "/etc/passwd", "/etc/group", "/etc/hosts", "/usr/share/zoneinfo/UTC", "/bin/sh" };
	char aside[200];
	for (int i = 0; i < 5; i++) {
		struct stat s;
		printf("%s is there %d\n", files[i], stat(files[i], &s) == 0);
		kept("unlink", files[i], (errno = 0, unlink(files[i])));
		kept("unlinkat", files[i], (errno = 0, unlinkat(AT_FDCWD, files[i], 0)));
		kept("remove", files[i], (errno = 0, remove(files[i])));
		snprintf(aside, sizeof aside, "%s.aside", files[i]);
		kept("rename", files[i], (errno = 0, rename(files[i], aside)));
	}
	kept("rmdir", "/etc", (errno = 0, rmdir("/etc")));
	kept("rmdir", "/usr/share/zoneinfo", (errno = 0, rmdir("/usr/share/zoneinfo")));
	// What is not there at all still says so.
	kept("unlink", "/etc/no-such-file", (errno = 0, unlink("/etc/no-such-file")));
	kept("rename", "/etc/no-such-file", (errno = 0, rename("/etc/no-such-file", "/etc/other")));
	kept("rmdir", "/etc/no-such-folder", (errno = 0, rmdir("/etc/no-such-folder")));
	return 0;
}
