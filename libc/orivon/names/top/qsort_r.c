#include "orivon_any.h"
#include <stdlib.h>
#include <string.h>
#include <errno.h>

typedef int (*compare)(const void *, const void *, void *);

static void swap(char *a, char *b, size_t width)
{
	while (width) {
		char t[64];
		size_t n = width < sizeof t ? width : sizeof t;
		memcpy(t, a, n);
		memcpy(a, b, n);
		memcpy(b, t, n);
		a += n, b += n, width -= n;
	}
}

static void sift(char *base, size_t root, size_t end, size_t width, compare cmp, void *arg)
{
	for (size_t child; (child = 2 * root + 1) < end; root = child) {
		if (child + 1 < end && cmp(base + child * width, base + (child + 1) * width, arg) < 0) child++;
		if (cmp(base + root * width, base + child * width, arg) >= 0) return;
		swap(base + root * width, base + child * width, width);
	}
}

static void merge(char *base, char *spare, size_t count, size_t width, compare cmp, void *arg)
{
	if (count < 2) return;
	size_t half = count / 2;
	char *right = base + half * width, *end = base + count * width;
	merge(base, spare, half, width, cmp, arg);
	merge(right, spare, count - half, width, cmp, arg);
	memcpy(spare, base, half * width);
	char *a = spare, *a_end = spare + half * width, *out = base;
	while (a < a_end && right < end) {
		if (cmp(a, right, arg) <= 0) memcpy(out, a, width), a += width;
		else memcpy(out, right, width), right += width;
		out += width;
	}
	memcpy(out, a, a_end - a);
}

// A stable merge sort, as glibc's is when it has the memory; a heap sort, which needs none, when it has not.
struct other {
	compare cmp;
	void *arg;
};

/* A comparison declared with another type, called through the host. */
static int call_other(const void *a, const void *b, void *p)
{
	const struct other *o = p;
	return __orivon_call_as(ORIVON_ANY(o->cmp), "ippp", (long long[]){ORIVON_WORD(a), ORIVON_WORD(b), ORIVON_WORD(o->arg)});
}

/* qsort() calls it by this name: a program may have a qsort_r of its own, such as BSD's. */
void __orivon_qsort_r(void *base, size_t count, size_t width, compare cmp, void *arg)
{
	struct other other = {cmp, arg};
	if (!__orivon_is(ORIVON_ANY(cmp), "ippp")) cmp = call_other, arg = &other;
	if (count < 2 || !width) return;
	int before = errno;
	char *spare = malloc(count / 2 * width);
	errno = before;
	if (spare) {
		merge(base, spare, count, width, cmp, arg);
		free(spare);
		return;
	}
	for (size_t i = count / 2; i--;) sift(base, i, count, width, cmp, arg);
	for (size_t end = count - 1; end; end--) {
		swap(base, (char *)base + end * width, width);
		sift(base, 0, end, width, cmp, arg);
	}
}

extern __typeof(__orivon_qsort_r) qsort_r __attribute__((__weak__, __alias__("__orivon_qsort_r")));
