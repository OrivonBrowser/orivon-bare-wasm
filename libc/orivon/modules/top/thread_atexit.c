// What runs a C++ thread_local's destructor, as glibc's does: when its thread ends, before pthread key destructors, and at exit()
// before atexit functions and static destructors. Without it libc++abi runs the main thread's from a static destructor, after
// objects the thread_local may still use are gone.
#include <stdlib.h>

struct later {
	void (*run)(void *);
	void *object;
	struct later *next;
};

static _Thread_local struct later *list;

int __cxa_thread_atexit_impl(void (*run)(void *), void *object, void *dso)
{
	struct later *entry = malloc(sizeof *entry);
	if (!entry)
		return -1;
	*entry = (struct later){ run, object, list };
	list = entry;
	return 0;
}

void __orivon_thread_atexit_run(void)
{
	while (list) {
		struct later *entry = list;
		list = entry->next;
		entry->run(entry->object);
		free(entry);
	}
}
