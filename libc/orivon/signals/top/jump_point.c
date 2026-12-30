/* What scripts/clang has the compiler call in each block of a function that holds a setjmp and a loop, in the builds with exceptions: a signal is
 * taken here, inside a call, so that a handler's siglongjmp back into that same function is caught there. The host leaves the loops
 * of such a function alone, which it knows by the export. */
#include "orivon_signals.h"

extern __thread int __orivon_preempt_word;
void __orivon_preempt(void);

/* Exported by both names, the compiler's for the shared libraries a program loads. An export_name would take the place of both. */
__attribute__((visibility("default"), used))
void __sanitizer_cov_trace_pc(void)
{
	if (__builtin_expect(__orivon_preempt_word, 0)) __orivon_preempt();
}
extern __attribute__((visibility("default"), used, alias("__sanitizer_cov_trace_pc")))
void __orivon_jump_point(void);
