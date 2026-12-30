/* What glibc's <string.h> has beyond musl's. */
const char *strerrorname_np(int);
const char *strerrordesc_np(int);
const char *sigabbrev_np(int);
const char *sigdescr_np(int);
char *strfry(char *);
void *memfrob(void *, size_t);
#define strndupa(s, n) (__extension__({ const char *__from = (s); size_t __size = strnlen(__from, (n)); \
	char *__to = (char *)__builtin_alloca(__size + 1); __to[__size] = 0; (char *)memcpy(__to, __from, __size); }))
