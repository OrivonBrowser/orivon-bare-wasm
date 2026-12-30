/* What glibc's <wchar.h> has beyond musl's. */
#ifdef _GNU_SOURCE
wchar_t *wcschrnul(const wchar_t *, wchar_t);
wchar_t *wmempcpy(wchar_t *__restrict, const wchar_t *__restrict, size_t);
long long wcstoq(const wchar_t *__restrict, wchar_t **__restrict, int);
unsigned long long wcstouq(const wchar_t *__restrict, wchar_t **__restrict, int);
#endif
size_t wcslcpy(wchar_t *__restrict, const wchar_t *__restrict, size_t);
size_t wcslcat(wchar_t *__restrict, const wchar_t *__restrict, size_t);
#if defined(_GNU_SOURCE) && !defined(__cplusplus)
struct __locale_struct;
long wcstol_l(const wchar_t *__restrict, wchar_t **__restrict, int, struct __locale_struct *);
unsigned long wcstoul_l(const wchar_t *__restrict, wchar_t **__restrict, int, struct __locale_struct *);
long long wcstoll_l(const wchar_t *__restrict, wchar_t **__restrict, int, struct __locale_struct *);
unsigned long long wcstoull_l(const wchar_t *__restrict, wchar_t **__restrict, int, struct __locale_struct *);
float wcstof_l(const wchar_t *__restrict, wchar_t **__restrict, struct __locale_struct *);
double wcstod_l(const wchar_t *__restrict, wchar_t **__restrict, struct __locale_struct *);
long double wcstold_l(const wchar_t *__restrict, wchar_t **__restrict, struct __locale_struct *);
#endif
