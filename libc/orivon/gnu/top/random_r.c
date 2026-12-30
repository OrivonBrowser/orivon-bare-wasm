// random() and drand48() over a state the caller keeps: the numbers glibc gives for the same seeds.
#define _GNU_SOURCE
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef int32_t __attribute__((__aligned__(1), __may_alias__)) word;
enum { KINDS = 5 };
static const unsigned char degrees[] = { 0, 7, 15, 31, 63 }, seps[] = { 0, 3, 1, 3, 1 };
static const unsigned short sizes[] = { 8, 32, 64, 128, 256 };

static int refused(void)
{
	errno = EINVAL;
	return -1;
}

int random_r(struct random_data *restrict d, int *restrict result)
{
	if (!d || !result || !d->__orivon_words) return refused();
	word *x = (word *)d->__orivon_words;
	if (!d->__orivon_kind) {
		*result = x[0] = ((uint32_t)x[0] * 1103515245u + 12345u) & 0x7fffffff;
		return 0;
	}
	uint32_t v = (uint32_t)x[d->__orivon_front] + (uint32_t)x[d->__orivon_rear];
	x[d->__orivon_front] = v;
	if (++d->__orivon_front == degrees[d->__orivon_kind]) d->__orivon_front = 0;
	if (++d->__orivon_rear == degrees[d->__orivon_kind]) d->__orivon_rear = 0;
	*result = v >> 1;
	return 0;
}

int srandom_r(unsigned seed, struct random_data *d)
{
	if (!d || !d->__orivon_words || (unsigned)d->__orivon_kind >= KINDS) return -1;
	word *x = (word *)d->__orivon_words;
	int kind = d->__orivon_kind, unused;
	x[0] = seed ? seed : 1;
	if (!kind) return 0;
	int32_t v = x[0];
	for (int i = 1; i < degrees[kind]; i++) {
		int32_t hi = v / 127773, lo = v % 127773;
		v = 16807 * lo - 2836 * hi;
		if (v < 0) v += 2147483647;
		x[i] = v;
	}
	d->__orivon_front = seps[kind];
	d->__orivon_rear = 0;
	for (int i = 10 * degrees[kind]; i > 0; i--) random_r(d, &unused);
	return 0;
}

// The word before the state says its kind and where its rear index stands, as setstate() reads it.
static void keep(struct random_data *d)
{
	if (d->__orivon_words) ((word *)d->__orivon_words)[-1] = d->__orivon_kind ? KINDS * d->__orivon_rear + d->__orivon_kind : 0;
}

int initstate_r(unsigned seed, char *restrict state, size_t size, struct random_data *restrict d)
{
	if (!d || size < sizes[0]) return refused();
	keep(d);
	int kind = KINDS - 1;
	while (size < sizes[kind]) kind--;
	d->__orivon_kind = kind;
	d->__orivon_words = (int *)((word *)state + 1);
	srandom_r(seed, d);
	keep(d);
	return 0;
}

int setstate_r(char *restrict state, struct random_data *restrict d)
{
	if (!d || !state) return refused();
	keep(d);
	word *x = (word *)state + 1;
	int kind = (uint32_t)x[-1] % KINDS;
	if (kind) {
		d->__orivon_rear = (uint32_t)x[-1] / KINDS % degrees[kind];
		d->__orivon_front = (d->__orivon_rear + seps[kind]) % degrees[kind];
	}
	d->__orivon_kind = kind;
	d->__orivon_words = (int *)x;
	return 0;
}

static uint64_t step(unsigned short x[3], struct drand48_data *d)
{
	if (!d->__init) {
		d->__a = 0x5deece66dull;
		d->__c = 0xb;
		d->__init = 1;
	}
	uint64_t v = (x[0] | (uint64_t)x[1] << 16 | (uint64_t)x[2] << 32) * d->__a + d->__c;
	x[0] = v;
	x[1] = v >> 16;
	x[2] = v >> 32;
	return v & 0xffffffffffffull;
}

int erand48_r(unsigned short x[3], struct drand48_data *restrict d, double *restrict result)
{
	*result = step(x, d) * 0x1p-48;
	return 0;
}

int nrand48_r(unsigned short x[3], struct drand48_data *restrict d, long *restrict result)
{
	*result = step(x, d) >> 17;
	return 0;
}

int jrand48_r(unsigned short x[3], struct drand48_data *restrict d, long *restrict result)
{
	*result = (int32_t)(step(x, d) >> 16);
	return 0;
}

int drand48_r(struct drand48_data *restrict d, double *restrict result) { return erand48_r(d->__x, d, result); }
int lrand48_r(struct drand48_data *restrict d, long *restrict result) { return nrand48_r(d->__x, d, result); }
int mrand48_r(struct drand48_data *restrict d, long *restrict result) { return jrand48_r(d->__x, d, result); }

int seed48_r(unsigned short seed[3], struct drand48_data *d)
{
	memcpy(d->__old_x, d->__x, sizeof d->__x);
	memcpy(d->__x, seed, sizeof d->__x);
	d->__a = 0x5deece66dull;
	d->__c = 0xb;
	d->__init = 1;
	return 0;
}

int srand48_r(long seed, struct drand48_data *d)
{
	d->__x[0] = 0x330e;
	d->__x[1] = seed;
	d->__x[2] = seed >> 16;
	d->__a = 0x5deece66dull;
	d->__c = 0xb;
	d->__init = 1;
	return 0;
}

int lcong48_r(unsigned short given[7], struct drand48_data *d)
{
	memcpy(d->__x, given, sizeof d->__x);
	d->__a = given[3] | (uint64_t)given[4] << 16 | (uint64_t)given[5] << 32;
	d->__c = given[6];
	d->__init = 1;
	return 0;
}
