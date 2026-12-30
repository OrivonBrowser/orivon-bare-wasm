// The number and time readers glibc has for a locale of the caller's. Every locale reads numbers and times as C's does here.
#define _GNU_SOURCE
#include <locale.h>
#include <stdlib.h>
#include <time.h>
#include <wchar.h>

long strtol_l(const char *restrict s, char **restrict end, int base, locale_t l) { return strtol(s, end, base); }
unsigned long strtoul_l(const char *restrict s, char **restrict end, int base, locale_t l) { return strtoul(s, end, base); }
long long strtoll_l(const char *restrict s, char **restrict end, int base, locale_t l) { return strtoll(s, end, base); }
unsigned long long strtoull_l(const char *restrict s, char **restrict end, int base, locale_t l) { return strtoull(s, end, base); }
long wcstol_l(const wchar_t *restrict s, wchar_t **restrict end, int base, locale_t l) { return wcstol(s, end, base); }
unsigned long wcstoul_l(const wchar_t *restrict s, wchar_t **restrict end, int base, locale_t l) { return wcstoul(s, end, base); }
long long wcstoll_l(const wchar_t *restrict s, wchar_t **restrict end, int base, locale_t l) { return wcstoll(s, end, base); }
unsigned long long wcstoull_l(const wchar_t *restrict s, wchar_t **restrict end, int base, locale_t l) { return wcstoull(s, end, base); }
float wcstof_l(const wchar_t *restrict s, wchar_t **restrict end, locale_t l) { return wcstof(s, end); }
double wcstod_l(const wchar_t *restrict s, wchar_t **restrict end, locale_t l) { return wcstod(s, end); }
long double wcstold_l(const wchar_t *restrict s, wchar_t **restrict end, locale_t l) { return wcstold(s, end); }
char *strptime_l(const char *restrict s, const char *restrict format, struct tm *restrict tm, locale_t l) { return strptime(s, format, tm); }
