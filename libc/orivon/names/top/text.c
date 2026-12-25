#include <libintl.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <unistd.h>
#include <pwd.h>

// Messages are UTF-8, which is the one codeset there is; a domain that was given it says so.
static struct bound {
	struct bound *next;
	int utf8;
	char domain[];
} *bound;

char *bind_textdomain_codeset(const char *domain, const char *codeset)
{
	if (!domain || !*domain) return 0;
	struct bound *b = bound;
	while (b && strcmp(b->domain, domain)) b = b->next;
	if (codeset) {
		if (strcasecmp(codeset, "UTF-8") && strcasecmp(codeset, "UTF8")) {
			errno = EINVAL;
			return 0;
		}
		if (!b) {
			b = calloc(1, sizeof *b + strlen(domain) + 1);
			if (!b) return 0;
			strcpy(b->domain, domain);
			b->next = bound;
			bound = b;
		}
		b->utf8 = 1;
	}
	return b && b->utf8 ? "UTF-8" : 0;
}

void *memalign(size_t alignment, size_t size)
{
	size_t power = sizeof(void *);
	while (power < alignment && power) power <<= 1;
	if (!power) {
		errno = EINVAL;
		return 0;
	}
	void *p = 0;
	int e = posix_memalign(&p, power, size);
	if (e) errno = e;
	return p;
}

void *valloc(size_t size)
{
	return memalign(sysconf(_SC_PAGESIZE), size);
}

void *pvalloc(size_t size)
{
	size_t page = sysconf(_SC_PAGESIZE);
	if (size > (size_t)-1 - page) {
		errno = ENOMEM;
		return 0;
	}
	return aligned_alloc(page, (size + page - 1) & -page);
}

// The login name is the user's own: nothing here logs anybody in on a terminal.
int getlogin_r(char *name, size_t size)
{
	struct passwd pw, *found;
	char buf[1024];
	int e = getpwuid_r(getuid(), &pw, buf, sizeof buf, &found);
	if (e) return e;
	if (!found) return ENXIO;
	if (strlen(found->pw_name) >= size) return ERANGE;
	strcpy(name, found->pw_name);
	return 0;
}

char *getlogin(void)
{
	static char name[256];
	int e = getlogin_r(name, sizeof name);
	if (e) {
		errno = e;
		return 0;
	}
	return name;
}
