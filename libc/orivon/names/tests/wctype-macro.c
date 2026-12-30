// A program that has made a macro of a wctype name before <wchar.h>, as glibc allows: it declares none of them there.
// covers: f:wcslen
#include <wctype.h>
static int mine(int c) { return c == 'x'; }
#define iswalpha mine
#include <wchar.h>
#include <stdio.h>

int main(void) {
    printf("%d %d %zu\n", iswalpha('x'), iswalpha('a'), wcslen(L"abc"));
    return 0;
}
