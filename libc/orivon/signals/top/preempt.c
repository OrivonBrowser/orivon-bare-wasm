/* Where a thread that only computes takes its signals. The host rewrites a program's loops to read the word here when the
 * module exports __orivon_preempt, and calls it once the host has set the word. */
#include "orivon_signals.h"

/* Above zero inside a lock of the library's own (locks, streams, malloc), where no handler may run. */
__thread int __orivon_busy;
/* Set by the host when a signal is pending for this thread. */
__thread int __orivon_preempt_word;

__attribute__((import_module("orivon_32v1"), import_name("preempt"))) void __orivon_preempt_host(void);

__attribute__((export_name("__orivon_preempt")))
void __orivon_preempt(void)
{
	if (!__orivon_busy) __orivon_preempt_host();
}

__attribute__((export_name("__orivon_preempt_word_at")))
int __orivon_preempt_word_at(void)
{
	return (int)&__orivon_preempt_word;
}

int __orivon_host_has(int bit);

/* Tells the host where this thread's word is, once its thread-local storage exists. A host older than `preempt` is not called. */
void __orivon_preempt_arm(void)
{
	if (__orivon_host_has(2)) __orivon_preempt_host();
}
