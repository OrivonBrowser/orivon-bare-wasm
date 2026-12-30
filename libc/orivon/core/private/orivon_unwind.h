#ifndef ORIVON_UNWIND_H
#define ORIVON_UNWIND_H

/* Calls run(arg) with the end of the thread as its bound: pthread_exit in it unwinds to here, and does not come back. */
void *__orivon_until_end(void *(*run)(void *), void *arg);
/* Unwinds to there; comes back where nothing unwinds. */
void __orivon_unwind(void);
/* Runs every handler of pthread_cleanup_push that is left. */
void __orivon_all_handlers(void);
/* What is left of the end of a thread once its stack is unwound. */
_Noreturn void __orivon_thread_end(void);

#endif
