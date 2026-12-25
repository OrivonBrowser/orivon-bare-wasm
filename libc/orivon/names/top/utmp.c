// The records of who is logged in, in the file programs name (/var/run/utmp unless utmpname says otherwise), as glibc
// keeps them. No file is no record: nothing here logs anybody in.
#include <utmp.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>

static char *path;
static int fd = -1, writable;
static off_t position;
static struct utmpx record;

static const char *file_name(void)
{
	return path ? path : _PATH_UTMP;
}

static int open_file(void)
{
	if (fd >= 0) return 1;
	writable = 1;
	fd = open(file_name(), O_RDWR | O_CLOEXEC);
	if (fd < 0) {
		writable = 0;
		fd = open(file_name(), O_RDONLY | O_CLOEXEC);
	}
	position = 0;
	return fd >= 0;
}

void setutxent(void)
{
	if (open_file()) position = 0;
}

void endutxent(void)
{
	if (fd >= 0) close(fd);
	fd = -1;
}

struct utmpx *getutxent(void)
{
	if (!open_file()) return 0;
	if (pread(fd, &record, sizeof record, position) != sizeof record) return 0;
	position += sizeof record;
	return &record;
}

static int is_process(short type)
{
	return type >= INIT_PROCESS && type <= DEAD_PROCESS;
}

static int same_id(const struct utmpx *a, const struct utmpx *b)
{
	if (is_process(b->ut_type))
		return is_process(a->ut_type) && !strncmp(a->ut_id, b->ut_id, sizeof a->ut_id);
	return a->ut_type == b->ut_type;
}

struct utmpx *getutxid(const struct utmpx *want)
{
	struct utmpx key = *want, *found;
	if (key.ut_type < RUN_LVL || key.ut_type > DEAD_PROCESS) {
		errno = EINVAL;
		return 0;
	}
	while ((found = getutxent()))
		if (same_id(found, &key)) return found;
	errno = ESRCH;
	return 0;
}

struct utmpx *getutxline(const struct utmpx *want)
{
	struct utmpx key = *want, *found;
	while ((found = getutxent()))
		if ((found->ut_type == USER_PROCESS || found->ut_type == LOGIN_PROCESS) &&
		    !strncmp(found->ut_line, key.ut_line, sizeof key.ut_line))
			return found;
	errno = ESRCH;
	return 0;
}

struct utmpx *pututxline(const struct utmpx *line)
{
	struct utmpx copy = *line;
	if (!open_file()) return 0;
	if (!writable) {
		errno = EBADF;
		return 0;
	}
	off_t at = 0;
	struct utmpx there;
	while (pread(fd, &there, sizeof there, at) == sizeof there && !same_id(&there, &copy)) at += sizeof there;
	if (pwrite(fd, &copy, sizeof copy, at) != sizeof copy) return 0;
	position = at + sizeof copy;
	record = copy;
	return &record;
}

int utmpxname(const char *name)
{
	char *copy = strdup(name);
	if (!copy) return -1;
	endutxent();
	free(path);
	path = copy;
	return 0;
}

void updwtmpx(const char *file, const struct utmpx *line)
{
	int out = open(file, O_WRONLY | O_APPEND | O_CLOEXEC);
	if (out < 0) return;
	write(out, line, sizeof *line);
	close(out);
}

weak_alias(setutxent, setutent);
weak_alias(endutxent, endutent);
weak_alias(getutxent, getutent);
weak_alias(getutxid, getutid);
weak_alias(getutxline, getutline);
weak_alias(pututxline, pututline);
weak_alias(utmpxname, utmpname);
weak_alias(updwtmpx, updwtmp);
