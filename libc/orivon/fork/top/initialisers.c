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

/* How many initialisers this thread is in; and, in a forked child, how many the thread that forked was in and has not ended, which go on. */
static __thread int inside;
static volatile int kept;

void __orivon_initialisers_forked(void)
{
	kept = inside;
}

/* Whether the caller is to run it, and then to call __orivon_initialiser_ends. */
int __orivon_initialiser_starts(volatile int *word)
{
	for (;;) {
		int found = a_cas(word, 0, FORKS | STARTED);
		if (!found) break;
		if (found & 1) return 0;
		if (((unsigned)found ^ FORKS) >> FORK_SHIFT) {
			/* Started before the fork, by a thread that is not here or by the one that forked. */
			int left = kept;
			if (left) __wait(&kept, 0, left, 1);
			else if (a_cas(word, found, FORKS | STARTED) == found) break;
			continue;
		}
		if (!(found & WAITED) && a_cas(word, found, found | WAITED) != found) continue;
		__wait(word, 0, found | WAITED, 1);
	}
	inside++;
	return 1;
}

/* `value`: done, or 0 where it failed and the next caller runs it. */
void __orivon_initialiser_ends(volatile int *word, int value)
{
	unsigned was = a_swap(word, value);
	inside--;
	if ((was ^ FORKS) >> FORK_SHIFT) {
		a_dec(&kept);
		__wake(&kept, -1, 1);
	}
	if (was & WAITED) __wake(word, -1, 1);
}
