// The walk of a tree, one entry a call. The working folder is never changed: fts_accpath is the path itself, which names
// the entry from wherever the program started.
#include "orivon_any.h"
#include <fts.h>
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>

enum { BEFORE, WALKING, DONE };

static void release(FTSENT *e)
{
	if (!e) return;
	free(e->fts_path);
	free(e->fts_statp);
	free(e);
}

static void release_list(FTSENT *e)
{
	while (e) {
		FTSENT *next = e->fts_link;
		release(e);
		e = next;
	}
}

static FTSENT *entry(const char *path, const char *name, FTSENT *parent)
{
	size_t n = strlen(name);
	FTSENT *e = calloc(1, sizeof *e + n + 1);
	if (!e) return 0;
	memcpy(e->fts_name, name, n);
	e->fts_namelen = n;
	e->fts_path = strdup(path);
	e->fts_statp = calloc(1, sizeof *e->fts_statp);
	if (!e->fts_path || !e->fts_statp) {
		release(e);
		return 0;
	}
	e->fts_accpath = e->fts_path;
	e->fts_pathlen = strlen(path);
	e->fts_parent = parent;
	e->fts_level = parent ? parent->fts_level + 1 : FTS_ROOTPARENTLEVEL;
	e->fts_instr = FTS_NOINSTR;
	return e;
}

// What the entry is: stat for what is followed, lstat for what is not.
static void look(FTS *fts, FTSENT *e, int follow)
{
	struct stat *s = e->fts_statp;
	int dot = e->fts_level > FTS_ROOTLEVEL && (!strcmp(e->fts_name, ".") || !strcmp(e->fts_name, ".."));
	follow |= !!(fts->fts_options & FTS_LOGICAL);
	follow |= (fts->fts_options & FTS_COMFOLLOW) && e->fts_level == FTS_ROOTLEVEL;
	e->fts_errno = 0;
	if ((follow ? stat : lstat)(e->fts_path, s)) {
		int why = errno;
		if (follow && !lstat(e->fts_path, s) && S_ISLNK(s->st_mode)) {
			e->fts_info = FTS_SLNONE;
			return;
		}
		e->fts_errno = why;
		memset(s, 0, sizeof *s);
		e->fts_info = FTS_NS;
		return;
	}
	e->fts_dev = s->st_dev;
	e->fts_ino = s->st_ino;
	e->fts_nlink = s->st_nlink;
	if (S_ISDIR(s->st_mode)) {
		if (dot) e->fts_info = FTS_DOT;
		else {
			e->fts_info = FTS_D;
			// A folder that is one of its own parents is a cycle, reached over a link.
			for (FTSENT *p = e->fts_parent; p && p->fts_level >= FTS_ROOTLEVEL; p = p->fts_parent)
				if (p->fts_ino == e->fts_ino && p->fts_dev == e->fts_dev && e->fts_ino) {
					e->fts_info = FTS_DC;
					e->fts_cycle = p;
				}
		}
	} else if (S_ISLNK(s->st_mode)) e->fts_info = FTS_SL;
	else if (S_ISREG(s->st_mode)) e->fts_info = FTS_F;
	else e->fts_info = FTS_DEFAULT;
}

// The comparison of the program takes two pointers to entries, which is what the elements of the array are.
static int compare(const void *a, const void *b, void *fts)
{
	FTS *tree = fts;
	return ORIVON_CALL("ipp", tree->fts_compar, ((long long[]){ORIVON_WORD(a), ORIVON_WORD(b)}), (const FTSENT **)a, (const FTSENT **)b);
}

static FTSENT *order(FTS *fts, FTSENT *head, size_t count)
{
	if (!fts->fts_compar || count < 2) return head;
	FTSENT **all = malloc(count * sizeof *all);
	if (!all) return head;
	size_t i = 0;
	for (FTSENT *e = head; e; e = e->fts_link) all[i++] = e;
	qsort_r(all, count, sizeof *all, compare, fts);
	for (i = 0; i + 1 < count; i++) all[i]->fts_link = all[i + 1];
	all[count - 1]->fts_link = 0;
	head = all[0];
	free(all);
	return head;
}

// The entries of a folder. Null with errno 0 for an empty one.
static FTSENT *list(FTS *fts, FTSENT *folder, int *failed)
{
	*failed = 0;
	DIR *d = opendir(folder->fts_path);
	if (!d) {
		*failed = errno;
		return 0;
	}
	FTSENT *head = 0, **tail = &head;
	size_t count = 0, base = folder->fts_pathlen;
	int slash = base && folder->fts_path[base - 1] != '/';
	struct dirent *item;
	while ((item = readdir(d))) {
		if (!(fts->fts_options & FTS_SEEDOT) && (!strcmp(item->d_name, ".") || !strcmp(item->d_name, ".."))) continue;
		size_t n = strlen(item->d_name);
		char *path = malloc(base + slash + n + 1);
		if (!path) {
			*failed = ENOMEM;
			break;
		}
		memcpy(path, folder->fts_path, base);
		if (slash) path[base] = '/';
		memcpy(path + base + slash, item->d_name, n + 1);
		FTSENT *e = entry(path, item->d_name, folder);
		free(path);
		if (!e) {
			*failed = ENOMEM;
			break;
		}
		look(fts, e, 0);
		*tail = e;
		tail = &e->fts_link;
		count++;
	}
	closedir(d);
	return order(fts, head, count);
}

FTS *fts_open(char *const *paths, int options, int (*compar)(const FTSENT **, const FTSENT **))
{
	if ((options & ~FTS_OPTIONMASK) || !(options & (FTS_LOGICAL | FTS_PHYSICAL))) {
		errno = EINVAL;
		return 0;
	}
	FTS *fts = calloc(1, sizeof *fts);
	FTSENT *parent = entry("", "", 0);
	if (!fts || !parent) goto failed;
	fts->fts_options = options;
	fts->fts_compar = compar;
	FTSENT *head = 0, **tail = &head;
	size_t count = 0;
	for (; *paths; paths++, count++) {
		if (!**paths) {
			errno = ENOENT;
			release_list(head);
			goto failed;
		}
		// The name of a root is its last part; its path is what was given.
		const char *slash = strrchr(*paths, '/');
		FTSENT *e = entry(*paths, slash && slash[1] ? slash + 1 : *paths, parent);
		if (!e) {
			release_list(head);
			goto failed;
		}
		look(fts, e, 0);
		if (e->fts_info == FTS_DOT) e->fts_info = FTS_D;
		*tail = e;
		tail = &e->fts_link;
	}
	fts->fts_roots = parent;
	fts->fts_child = order(fts, head, count);
	return fts;
failed:
	release(parent);
	free(fts);
	return 0;
}

static FTSENT *enter(FTS *fts, FTSENT *e)
{
	fts->fts_cur = e;
	return e;
}

// After an entry and all below it: the next beside it, or its folder once more.
static FTSENT *after(FTS *fts, FTSENT *e)
{
	FTSENT *next = e->fts_link, *parent = e->fts_parent;
	release(e);
	while (next && next->fts_instr == FTS_SKIP) {
		FTSENT *skipped = next;
		next = next->fts_link;
		release(skipped);
	}
	if (next) return enter(fts, next);
	if (parent->fts_level < FTS_ROOTLEVEL) {
		fts->fts_state = DONE;
		fts->fts_cur = 0;
		errno = 0;
		return 0;
	}
	parent->fts_info = parent->fts_errno ? FTS_ERR : FTS_DP;
	return enter(fts, parent);
}

FTSENT *fts_read(FTS *fts)
{
	FTSENT *e = fts->fts_cur;
	if (fts->fts_state == DONE) return 0;
	if (fts->fts_state == BEFORE) {
		fts->fts_state = WALKING;
		e = fts->fts_child;
		fts->fts_child = 0;
		if (!e) {
			fts->fts_state = DONE;
			return 0;
		}
		fts->fts_dev = e->fts_dev;
		return enter(fts, e);
	}
	int instr = e->fts_instr;
	e->fts_instr = FTS_NOINSTR;
	if (instr == FTS_AGAIN) {
		look(fts, e, 0);
		return e;
	}
	if (instr == FTS_FOLLOW && (e->fts_info == FTS_SL || e->fts_info == FTS_SLNONE)) {
		look(fts, e, 1);
		return e;
	}
	if (e->fts_info != FTS_D) return after(fts, e);
	if (instr == FTS_SKIP || ((fts->fts_options & FTS_XDEV) && e->fts_dev != fts->fts_dev)) {
		release_list(fts->fts_child);
		fts->fts_child = 0;
		e->fts_info = FTS_DP;
		return e;
	}
	int failed = 0;
	FTSENT *child = fts->fts_child ? fts->fts_child : list(fts, e, &failed);
	fts->fts_child = 0;
	if (failed && !child) {
		e->fts_info = FTS_DNR;
		e->fts_errno = failed;
		return e;
	}
	while (child && child->fts_instr == FTS_SKIP) {
		FTSENT *skipped = child;
		child = child->fts_link;
		release(skipped);
	}
	if (child) return enter(fts, child);
	e->fts_info = FTS_DP;
	return e;
}

FTSENT *fts_children(FTS *fts, int options)
{
	if (options && options != FTS_NAMEONLY) {
		errno = EINVAL;
		return 0;
	}
	errno = 0;
	if (fts->fts_state == DONE) return 0;
	if (fts->fts_state == BEFORE) return fts->fts_child;
	FTSENT *e = fts->fts_cur;
	if (e->fts_info != FTS_D) return 0;
	release_list(fts->fts_child);
	int failed;
	fts->fts_child = list(fts, e, &failed);
	errno = failed;
	return fts->fts_child;
}

int fts_set(FTS *fts, FTSENT *e, int instruction)
{
	if (instruction && instruction != FTS_AGAIN && instruction != FTS_FOLLOW && instruction != FTS_NOINSTR &&
	    instruction != FTS_SKIP) {
		errno = EINVAL;
		return 1;
	}
	e->fts_instr = instruction;
	return 0;
}

int fts_close(FTS *fts)
{
	// What is left of the walk: each entry, those beside it, and so up to the roots.
	if (fts->fts_state == BEFORE) release_list(fts->fts_child);
	else {
		release_list(fts->fts_child);
		FTSENT *e = fts->fts_cur;
		while (e && e->fts_level >= FTS_ROOTLEVEL) {
			FTSENT *parent = e->fts_parent;
			release_list(e);
			e = parent;
		}
	}
	release(fts->fts_roots);
	free(fts);
	return 0;
}
