// glibc's argz and envz lists, its walk through /etc/fstab, and the names of the heap checks it no longer has in its library.
#define _GNU_SOURCE
#include <argz.h>
#include <envz.h>
#include <fstab.h>
#include <mcheck.h>
#include <mntent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char __libc_single_threaded;

error_t argz_create(char *const argv[], char **restrict argz, size_t *restrict length)
{
	size_t all = 0;
	for (char *const *a = argv; *a; a++) all += strlen(*a) + 1;
	*argz = 0;
	*length = all;
	if (!all) return 0;
	char *at = *argz = malloc(all);
	if (!at) return ENOMEM;
	for (char *const *a = argv; *a; a++) at = stpcpy(at, *a) + 1;
	return 0;
}

// Empty texts between two separators are left out; one after the last is kept, as glibc keeps it.
error_t argz_create_sep(const char *restrict text, int separator, char **restrict argz, size_t *restrict length)
{
	size_t size = strlen(text) + 1;
	*argz = 0;
	*length = 0;
	if (size == 1) return 0;
	char *made = malloc(size), *at = made;
	if (!made) return ENOMEM;
	do {
		if (*text != (char)separator) *at++ = *text;
		else if (at > made && at[-1]) *at++ = 0;
	} while (*text++);
	*argz = made;
	*length = at - made;
	return 0;
}

size_t argz_count(const char *argz, size_t length)
{
	size_t n = 0;
	while (length) {
		size_t one = strlen(argz) + 1;
		argz += one;
		length -= one;
		n++;
	}
	return n;
}

void argz_extract(const char *restrict argz, size_t length, char **restrict argv)
{
	while (length) {
		size_t one = strlen(argz) + 1;
		*argv++ = (char *)argz;
		argz += one;
		length -= one;
	}
	*argv = 0;
}

void argz_stringify(char *argz, size_t length, int separator)
{
	while (length) {
		size_t one = strlen(argz) + 1;
		if (one >= length) break;
		argz[one - 1] = separator;
		argz += one;
		length -= one;
	}
}

error_t argz_append(char **restrict argz, size_t *restrict length, const char *restrict more, size_t size)
{
	char *made = realloc(*argz, *length + size);
	if (!made && *length + size) return ENOMEM;
	if (size) memcpy(made + *length, more, size);
	*argz = made;
	*length += size;
	return 0;
}

error_t argz_add(char **restrict argz, size_t *restrict length, const char *restrict text)
{
	return argz_append(argz, length, text, strlen(text) + 1);
}

error_t argz_add_sep(char **restrict argz, size_t *restrict length, const char *restrict text, int separator)
{
	char *more;
	size_t size;
	error_t e = argz_create_sep(text, separator, &more, &size);
	if (!e && size) e = argz_append(argz, length, more, size);
	free(more);
	return e;
}

void argz_delete(char **restrict argz, size_t *restrict length, char *restrict entry)
{
	if (!entry) return;
	size_t one = strlen(entry) + 1;
	*length -= one;
	memmove(entry, entry + one, *length - (entry - *argz));
	if (*length) return;
	free(*argz);
	*argz = 0;
}

error_t argz_insert(char **restrict argz, size_t *restrict length, char *restrict before, const char *restrict entry)
{
	if (!before) return argz_add(argz, length, entry);
	if (before < *argz || before >= *argz + *length) return EINVAL;
	while (before > *argz && before[-1]) before--;
	size_t place = before - *argz, size = strlen(entry) + 1;
	char *made = realloc(*argz, *length + size);
	if (!made) return ENOMEM;
	memmove(made + place + size, made + place, *length - place);
	memcpy(made + place, entry, size);
	*argz = made;
	*length += size;
	return 0;
}

char *argz_next(const char *restrict argz, size_t length, const char *restrict entry)
{
	if (!entry) return length ? (char *)argz : 0;
	if (entry < argz + length) entry = strchr(entry, 0) + 1;
	return entry >= argz + length ? 0 : (char *)entry;
}

error_t argz_replace(char **restrict argz, size_t *restrict length, const char *restrict text, const char *restrict with, unsigned *restrict count)
{
	size_t old = strlen(text), new = strlen(with), size = 0;
	unsigned found = 0;
	char *made = 0;
	if (!old) return 0;
	for (int writing = 0; writing < 2; writing++) {
		size = 0;
		for (char *entry = 0; (entry = argz_next(*argz, *length, entry));) {
			int changed = 0;
			for (char *at = entry;;) {
				char *next = strstr(at, text);
				size_t plain = next ? (size_t)(next - at) : strlen(at) + 1;
				if (made) memcpy(made + size, at, plain);
				size += plain;
				if (!next) break;
				if (made) memcpy(made + size, with, new);
				else changed = 1;
				size += new;
				at = next + old;
			}
			found += changed;
		}
		if (!found) return 0;
		if (!writing && !(made = malloc(size))) return ENOMEM;
	}
	free(*argz);
	*argz = made;
	*length = size;
	if (count) *count += found;
	return 0;
}

char *envz_entry(const char *restrict envz, size_t length, const char *restrict name)
{
	size_t n = strcspn(name, "=");
	for (char *entry = 0; (entry = argz_next(envz, length, entry));)
		if (!strncmp(entry, name, n) && (!entry[n] || entry[n] == '=')) return entry;
	return 0;
}

char *envz_get(const char *restrict envz, size_t length, const char *restrict name)
{
	char *entry = envz_entry(envz, length, name), *value = entry ? strchr(entry, '=') : 0;
	return value ? value + 1 : 0;
}

void envz_remove(char **restrict envz, size_t *restrict length, const char *restrict name)
{
	argz_delete(envz, length, envz_entry(*envz, *length, name));
}

error_t envz_add(char **restrict envz, size_t *restrict length, const char *restrict name, const char *restrict value)
{
	envz_remove(envz, length, name);
	if (!value) return argz_add(envz, length, name);
	size_t n = strlen(name), m = strlen(value) + 1;
	char *made = realloc(*envz, *length + n + 1 + m);
	if (!made) return ENOMEM;
	memcpy(made + *length, name, n);
	made[*length + n] = '=';
	memcpy(made + *length + n + 1, value, m);
	*envz = made;
	*length += n + 1 + m;
	return 0;
}

error_t envz_merge(char **restrict envz, size_t *restrict length, const char *restrict other, size_t size, int override)
{
	error_t e = 0;
	for (char *entry = 0; !e && (entry = argz_next(other, size, entry));) {
		char *old = envz_entry(*envz, *length, entry);
		if (old && !override) continue;
		argz_delete(envz, length, old);
		e = argz_add(envz, length, entry);
	}
	return e;
}

void envz_strip(char **restrict envz, size_t *restrict length)
{
	for (char *entry = *envz; entry && entry < *envz + *length;) {
		if (strchr(entry, '=')) entry = strchr(entry, 0) + 1;
		else argz_delete(envz, length, entry);
	}
}

static FILE *mounts;
static struct fstab mount;

int setfsent(void)
{
	if (mounts) rewind(mounts);
	else mounts = setmntent(_PATH_FSTAB, "r");
	return !!mounts;
}

void endfsent(void)
{
	if (mounts) endmntent(mounts);
	mounts = 0;
}

struct fstab *getfsent(void)
{
	static char line[4096];
	static struct mntent m;
	if ((!mounts && !setfsent()) || !getmntent_r(mounts, &m, line, sizeof line)) return 0;
	mount = (struct fstab){ m.mnt_fsname, m.mnt_dir, m.mnt_type, m.mnt_opts,
		hasmntopt(&m, FSTAB_RW) ? FSTAB_RW : hasmntopt(&m, FSTAB_RQ) ? FSTAB_RQ : hasmntopt(&m, FSTAB_RO) ? FSTAB_RO :
		hasmntopt(&m, FSTAB_SW) ? FSTAB_SW : hasmntopt(&m, FSTAB_XX) ? FSTAB_XX : "??", m.mnt_freq, m.mnt_passno };
	return &mount;
}

struct fstab *getfsspec(const char *name)
{
	struct fstab *f = 0;
	if (setfsent()) while ((f = getfsent()) && strcmp(f->fs_spec, name));
	return f;
}

struct fstab *getfsfile(const char *name)
{
	struct fstab *f = 0;
	if (setfsent()) while ((f = getfsent()) && strcmp(f->fs_file, name));
	return f;
}

int mcheck(void (*stop)(enum mcheck_status)) { return -1; }
int mcheck_pedantic(void (*stop)(enum mcheck_status)) { return -1; }
void mcheck_check_all(void) { }
enum mcheck_status mprobe(void *block) { return MCHECK_DISABLED; }
void mtrace(void) { }
void muntrace(void) { }
