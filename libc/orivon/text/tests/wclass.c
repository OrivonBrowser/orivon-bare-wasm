// covers: f:iswalnum f:iswalnum_l f:iswalpha f:iswalpha_l f:iswblank f:iswblank_l f:iswcntrl f:iswcntrl_l f:iswctype f:iswctype_l f:iswdigit f:iswdigit_l
// covers: f:iswgraph f:iswgraph_l f:iswlower f:iswlower_l f:iswprint f:iswprint_l f:iswpunct f:iswpunct_l f:iswspace f:iswspace_l f:iswupper f:iswupper_l
// covers: f:iswxdigit f:iswxdigit_l f:towctrans f:towctrans_l f:towlower f:towlower_l f:towupper f:towupper_l f:wctrans f:wctrans_l f:wctype f:wctype_l f:wcwidth f:wcswidth
#include <wchar.h>
#include <wctype.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>

#define CLASSES(X) X(alnum) X(alpha) X(blank) X(cntrl) X(digit) X(graph) X(lower) X(print) X(punct) X(space) X(upper) X(xdigit)
#define N(n) #n,
static const char *names[] = { CLASSES(N) };
#define F(n) isw##n,
static int (*plain[])(wint_t) = { CLASSES(F) };
#define G(n) isw##n##_l,
static int (*loc_[])(wint_t, locale_t) = { CLASSES(G) };

/* Code points whose class every Unicode version of the last fifteen years agrees on, and every Linux answers alike. */
static const unsigned cp[] = {
	0, 1, 8, 9, 10, 11, 12, 13, 31, 32, 33, 47, 48, 57, 58, 64, 65, 70, 71, 90, 91, 95, 96, 97, 102, 103, 122, 123, 126, 127,
	0x80, 0x9f, 0xa0, 0xa1, 0xab, 0xb5, 0xc0, 0xd7, 0xdf, 0xe0, 0xe9, 0xf7, 0xff, 0x100, 0x101, 0x130, 0x131, 0x178, 0x17f, 0x1c4, 0x1c5, 0x1c6,
	0x2bc, 0x391, 0x3a3, 0x3b1, 0x3c2, 0x3c3, 0x3c9, 0x410, 0x430, 0x401, 0x451, 0x531, 0x561, 0x5d0, 0x627, 0x660, 0x669, 0x966, 0x96f, 0xe01, 0x10a0, 0x10d0, 0x1e00, 0x1e9e, 0x1f00, 0x1f88,
	0x2000, 0x2002, 0x2003, 0x2007, 0x2009, 0x200b, 0x2028, 0x2029, 0x202f, 0x205f, 0x20ac, 0x2160, 0x2170, 0x2190, 0x3000, 0x3001, 0x3042, 0x30a2, 0x4e00, 0x9fa5, 0xac00,
	0xfeff, 0xff10, 0xff19, 0xff21, 0xff41, 0xfffd, 0xfffe, 0xffff, 0x10400, 0x10428, 0x1d7ce, 0x1f600, 0x20000, 0x2a6d6, 0x10ffff, 0x110000, 0x7fffffff };
#define NCP (int)(sizeof cp / sizeof *cp)

int main(void) {
	const char *locs[] = { "C", "C.UTF-8" };
	for (int g = 0; g < 2; g++) {
		printf("== %s %d\n", locs[g], setlocale(LC_ALL, locs[g]) != 0);
		locale_t l = newlocale(LC_ALL_MASK, locs[g], 0);
		/* one locale for the program, the other for _l: _l answers for its own */
		setlocale(LC_ALL, "C.UTF-8");
		for (int i = 0; i < NCP; i++) {
			wint_t c = cp[i];
			int bits = 0, diff = 0;
			for (int k = 0; k < 12; k++) {
				setlocale(LC_ALL, locs[g]);
				int v = plain[k](c) != 0;
				bits |= v << k;
				diff += (loc_[k](c, l) != 0) != v;
				diff += (iswctype(c, wctype(names[k])) != 0) != v;
				diff += (iswctype_l(c, wctype_l(names[k], l), l) != 0) != v;
			}
			/* Beyond ASCII the C locale of glibc knows no class and no case; here it is the same table as UTF-8's. */
			if (!g && c > 127) continue;
			printf("%06x", (unsigned)c);
			for (int k = 0; k < 12; k++) if (bits >> k & 1) printf(" %s", names[k]);
			printf(" | %x %x", (unsigned)towlower(c), (unsigned)towupper(c));
			diff += towlower_l(c, l) != towlower(c); diff += towupper_l(c, l) != towupper(c);
			diff += towctrans(c, wctrans("tolower")) != towlower(c); diff += towctrans(c, wctrans("toupper")) != towupper(c);
			diff += towctrans_l(c, wctrans_l("tolower", l), l) != towlower(c); diff += towctrans_l(c, wctrans_l("toupper", l), l) != towupper(c);
			if (diff) printf(" DIFFER %d", diff);
			printf("\n");
		}
		freelocale(l);
	}
	printf("WEOF:"); for (int k = 0; k < 12; k++) printf("%d", plain[k](WEOF) != 0); printf(" %d %d\n", towlower(WEOF) == WEOF, towupper(WEOF) == WEOF);
	printf("unknown: %d %d %d %d\n", wctype("nope") == 0, wctrans("nope") == 0, iswctype('a', 0) != 0, wctype("") == 0);
	/* widths, in C.UTF-8 */
	setlocale(LC_ALL, "C.UTF-8");
	static const unsigned w[] = { 0, 1, 7, 9, 10, 31, 32, 'a', 126, 127, 0x80, 0x9f, 0xa0, 0xad, 0xe9, 0x300, 0x301, 0x36f, 0x483, 0x591, 0x5d0, 0x64b, 0x903, 0x93c, 0xe31, 0x1100, 0x115f, 0x200b, 0x200d, 0x200e, 0x2060, 0x20d0, 0x2194, 0x231a, 0x2329, 0x2e80, 0x3000, 0x3041, 0x3099, 0x30a2, 0x3400, 0x4dbf, 0x4e00, 0x9fff, 0xa000, 0xac00, 0xd7a3, 0xf900, 0xfe00, 0xfe0f, 0xfe10, 0xfe20, 0xfeff, 0xff01, 0xff60, 0xff61, 0xffe0, 0xfffd, 0x1d165, 0x1f004, 0x1f300, 0x1f600, 0x1f64f, 0x1f900, 0x20000, 0x30000, 0xe0001, 0xe0100, 0x10fffd };
	printf("widths:"); for (int i = 0; i < (int)(sizeof w / sizeof *w); i++) printf(" %x=%d", w[i], wcwidth(w[i])); printf("\n");
	printf("wcswidth: %d %d %d %d %d %d\n", wcswidth(L"abc", 3), wcswidth(L"abc", 2), wcswidth(L"\x4e00" L"a\x301", 9), wcswidth(L"a\001b", 3), wcswidth(L"a\001b", 1), wcswidth(L"", 5));
	setlocale(LC_ALL, "C");
	printf("C widths: %d %d %d\n", wcwidth(L'a'), wcwidth(0), wcwidth(1));
	return 0;
}
