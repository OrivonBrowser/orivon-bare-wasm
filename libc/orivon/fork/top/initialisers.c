#include "pthread_impl.h"

/* What a C++ program runs once: the initialiser of a static object of a function, and std::call_once (libc/cxx/once.patch).
 *
 * The word is 0 before, `done` after, whose lowest bit is set, and in between STARTED, WAITED where others wait, and above them the
 * number of forks this memory had come through. A child of fork has the forking thread alone, so an initialiser that another thread was
 * in when the memory was copied is run again there, as pthread_once does it: nobody would ever end it. Only words are waited for, no
 * lock that all of them share, which a child would find held. */
#define STARTED 0x100
#define WAITED 0x200
#define FORK_SHIFT 10

extern weak int __orivon_forks;
#define FORKS ((&__orivon_forks ? (unsigned)__orivon_forks : 0u) << FORK_SHIFT)

/* The words whose initialisers this thread is in, the innermost last; and, in a forked child, those the thread that forked was in, which
 * go on there. One nested deeper than the list is long counts as going on, whoever ran it. */
enum { DEEP = 32 };
static __thread volatile int *mine[DEEP];
static __thread int inside;
static volatile int *kept[DEEP];
static int kept_count;

void __orivon_initialisers_forked(void)
{
	kept_count = inside;
	for (int i = 0; i < DEEP; i++) kept[i] = i < inside ? mine[i] : 0;
}

static int goes_on(volatile int *word)
{
	if (kept_count > DEEP) return 1;
	for (int i = 0; i < kept_count; i++) if (kept[i] == word) return 1;
	return 0;
}

/* Whether the caller is to run it, and then to call __orivon_initialiser_ends. */
int __orivon_initialiser_starts(volatile int *word)
{
	for (;;) {
		int found = a_cas(word, 0, FORKS | STARTED);
		if (!found) break;
		if (found & 1) return 0;
		/* Started before the fork, by a thread that is not here. */
		if (((unsigned)found ^ FORKS) >> FORK_SHIFT && !goes_on(word)) {
			if (a_cas(word, found, FORKS | STARTED) == found) break;
			continue;
		}
		if (!(found & WAITED) && a_cas(word, found, found | WAITED) != found) continue;
		__wait(word, 0, found | WAITED, 1);
	}
	if (inside < DEEP) mine[inside] = word;
	inside++;
	return 1;
}

/* `value`: done, or 0 where it failed and the next caller runs it. */
void __orivon_initialiser_ends(volatile int *word, int value)
{
	unsigned was = a_swap(word, value);
	inside--;
	if (was & WAITED) __wake(word, -1, 1);
}
