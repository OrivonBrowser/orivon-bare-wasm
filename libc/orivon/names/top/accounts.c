// The users and groups of a computer that has no /etc/passwd or /etc/group: the program's own, root and nobody, as the
// two files would list them, so that every lookup and listing reads the same accounts.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include "../passwd/pwf.h"

static const char *own_name(void)
{
	const char *name = getenv("USER");
	// A name the file's own separators would cut is no name. The program's user is not root, so it never takes root's name.
	return name && name[0] && !strpbrk(name, ":,\n") ? name : "user";
}

// The file, or a stream in memory that write() has filled. errno stays as the caller left it when the file is absent.
static FILE *file_or(const char *path, void (*write)(FILE *))
{
	int before = errno;
	FILE *f = fopen(path, "rbe");
	if (f || (errno != ENOENT && errno != ENOTDIR)) return f;
	f = fmemopen(0, 1024, "w+");
	if (!f) return 0;
	write(f);
	rewind(f);
	errno = before;
	return f;
}

static void users(FILE *f)
{
	const char *name = own_name(), *home = getenv("HOME");
	if (!home || !home[0] || strpbrk(home, ":\n") || strlen(home) > 600) home = "/";
	if (strcmp(name, "root")) fputs("root:x:0:0:root:/root:/bin/sh\n", f);
	fprintf(f, "%.64s:x:%u:%u::%s:/bin/sh\n", name, (unsigned)getuid(), (unsigned)getgid(), home);
	fputs("nobody:x:65534:65534:nobody:/nonexistent:/usr/sbin/nologin\n", f);
}

static void groups(FILE *f)
{
	const char *name = own_name();
	if (strcmp(name, "root")) fputs("root:x:0:\n", f);
	fprintf(f, "%.64s:x:%u:\n", name, (unsigned)getgid());
	fputs("nogroup:x:65534:\n", f);
}

FILE *__passwd_file(void)
{
	return file_or("/etc/passwd", users);
}

FILE *__group_file(void)
{
	return file_or("/etc/group", groups);
}
