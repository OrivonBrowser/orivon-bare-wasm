/* What glibc's <search.h> has beyond musl's. */
#ifndef __COMPAR_FN_T
#define __COMPAR_FN_T
typedef int (*__compar_fn_t)(const void *, const void *);
typedef __compar_fn_t comparison_fn_t;
#endif
void twalk_r(const void *, void (*)(const void *, VISIT, void *), void *);
