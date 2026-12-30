// The functions the tests of ../tests call by other declarations than these.
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static unsigned bits (float f) { unsigned u; memcpy(&u, &f, 4); return u; }
static unsigned low (double d) { unsigned u[2]; memcpy(u, &d, 8); return u[0]; }

void f_nothing (void) { printf("nothing\n"); }
int f_none (void) { printf("none\n"); return 41; }
int f_one (int a) { printf("one %d\n", a); return a + 1; }
int f_two (int a, int b) { printf("two %d %d\n", a, b); return a * 10 + b; }
int f_first (int a, int b) { (void)b; printf("first %d\n", a); return a; }
int f_more (int n, int a, int b) { if (n == 1) printf("more 1\n"); else if (n == 2) printf("more 2 %d\n", a); else printf("more 3 %d %d\n", a, b); return n; }
int f_five (int a, int b, int c, int d, int e) { printf("five %d %d %d %d %d\n", a, b, c, d, e); return e; }
void f_void (int a) { printf("void %d\n", a); }
char *f_name (int n) { static char *names[] = {"zero", "one", "two"}; return names[n]; }
unsigned char f_byte (unsigned char c) { printf("byte %d\n", c); return (unsigned char)(c + 1); }
short f_short (short s) { printf("short %d\n", s); return (short)(s - 1); }
int f_wide (long long a) { printf("wide %d\n", (int)a); return (int)a; }
int f_wide_last (int a, long long b) { printf("wide last %d %d\n", a, (int)b); return (int)b; }
long long f_long (int a) { printf("long %d\n", a); return 0x500000000LL + a; }
double f_double (double d) { printf("double %g\n", d); return d / 2; }
double f_half (double d) { printf("half %08x\n", low(d)); return d; }
float f_float (float f) { printf("float %08x\n", bits(f)); return 1.5f; }
int f_old (f, c, s) float f; char c; short s; { printf("old %g %d %d\n", f, c, s); return 3; }
double f_result (int a) { return a + 0.25; }
float f_small (int a) { return a + 0.5f; }
int f_text (const char *s) { printf("text %s\n", s); return (int)strlen(s); }
int f_call (int (*f)(int), int a) { return f(a); }
__attribute__((weak)) int f_weak (int a, int b) { printf("weak %d %d\n", a, b); return b; }
void *f_where (void) { return (void *)f_two; }
int f_strict (int a, const char *s, double d, int *p) { printf("strict %d %s %g %d\n", a, s, d, *p); return *p = 77; }
int f_say (const char *format, ...) { va_list list; va_start(list, format); int n = vprintf(format, list); va_end(list); return n; }
int f_sum (int n, ...) { va_list list; int sum = 0; va_start(list, n); while (n-- > 0) sum += va_arg(list, int); va_end(list); return sum; }
double f_mean (int n, ...) { va_list list; double sum = 0; int k = n; va_start(list, n); while (k-- > 0) sum += va_arg(list, double); va_end(list); return sum / n; }
int f_pad (int a, int b, ...) { va_list list; va_start(list, b); int c = va_arg(list, int); long long d = va_arg(list, long long); double e = va_arg(list, double); char *s = va_arg(list, char *); va_end(list); printf("pad %d %d %d %lld %g %s\n", a, b, c, d, e, s); return 0; }
