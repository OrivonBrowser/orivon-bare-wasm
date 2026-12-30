// build: eh
// flags: -O2
// An index that is a negative constant of an unsigned type, p[-sizeof(x)]: the word before p, as every processor with 32 or 64 bits
// adds it. OCaml's runtime reads the tag of a block so. Loads and stores of every width, atomics, through a loop, and beside them the
// ordinary indexes that must stay right.
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define N __attribute__((noinline))
N int byte_before(const void *p) { return ((const unsigned char *)p)[-sizeof(int)]; }
N int short_before(const short *p) { return p[(size_t)-1]; }
N int int_before(const int *p) { return *(p + (size_t)-1); }
N long long wide_before(const long long *p) { return p[-sizeof(char)]; }
N float float_before(const float *p) { return p[(size_t)-2]; }
N double double_before(const double *p) { return p[(size_t)-1]; }
N void set_byte(unsigned char *p, int v) { p[-sizeof(char)] = v; }
N void set_int(int *p, int v) { p[-sizeof(char)] = v; }
N void set_wide(long long *p, long long v) { p[(size_t)-1] = v; }
N void set_double(double *p, double v) { p[(size_t)-3] = v; }
N int add_atomic(_Atomic int *p, int v) { return atomic_fetch_add(&p[(size_t)-1], v); }
N int swap_atomic(_Atomic int *p, int was, int v) { return atomic_compare_exchange_strong(&p[(size_t)-1], &was, v); }
N void four_before(const int *p, int *to) { for (int i = 0; i < 4; i++) to[i] = p[(size_t)-4 + i] * 2; }
N void copy_before(char *to, const char *p) { memcpy(to, p + (size_t)-8, 8); }
struct head { unsigned size, tag; };
#define HEAD(p) ((struct head *)((char *)(p) + -sizeof(struct head)))
N void *make(unsigned size, unsigned tag) { struct head *h = malloc(sizeof *h + size); h->size = size, h->tag = tag; return h + 1; }
N unsigned size_of(void *p) { return HEAD(p)->size; }
N void retag(void *p, unsigned tag) { HEAD(p)->tag += tag; }
// Right without wrapping: signed, and variable.
N int signed_before(const int *p) { return p[-1]; }
N int around(const int *p, unsigned i) { return p[i - 1] * 100 + p[i + 1]; }
static int fixed[8] = {1, 2, 3, 4, 5, 6, 7, 8};
N int in_fixed(int i) { return fixed[i + 4] * 10 + fixed[i + 3]; }
int main(void) {
	int ints[8]; short shorts[8]; long long wides[4]; float floats[4]; double doubles[4]; int to[4]; char text[9] = {0};
	for (int i = 0; i < 8; i++) ints[i] = i * 1001 + 3, shorts[i] = i * -7;
	for (int i = 0; i < 4; i++) wides[i] = i * 10000000000LL, floats[i] = i + .5f, doubles[i] = i * 1.25;
	printf("byte %d short %d int %d\n", byte_before(ints + 1), short_before(shorts + 3), int_before(ints + 5));
	printf("wide %lld float %g double %g\n", wide_before(wides + 3), float_before(floats + 3), double_before(doubles + 2));
	set_byte((unsigned char *)(ints + 1), 0), set_int(ints + 7, -9), set_wide(wides + 1, -5), set_double(doubles + 3, -2.5);
	printf("set %d %d %lld %g\n", ints[0], ints[6], wides[0], doubles[0]);
	_Atomic int counts[2] = {40, 1};
	printf("atomic %d", add_atomic(counts + 1, 2)); printf(" %d", swap_atomic(counts + 1, 42, 7)); printf(" %d %d\n", counts[0], counts[1]);
	four_before(ints + 6, to); printf("four %d %d %d %d\n", to[0], to[1], to[2], to[3]);
	copy_before(text, "negative index" + 14); printf("copied \"%s\"\n", text);
	void *block = make(24, 245); retag(block, 5); printf("block %u %u\n", size_of(block), ((struct head *)block)[-1].tag);
	printf("signed %d around %d fixed %d %d\n", signed_before(ints + 3), around(ints, 2), in_fixed(-3), in_fixed(3));
	return 0;
}
