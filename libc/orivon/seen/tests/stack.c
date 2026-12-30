// The stack a thread is told it has: at most 864 KiB, whatever was asked, and the thread's own locals are inside it.
// covers: f:pthread_getattr_np
// linux: no, Linux gives the size that was asked for
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>

static void *told(void *asked) {
	pthread_attr_t at;
	void *low;
	size_t size;
	char here;
	if (pthread_getattr_np(pthread_self(), &at)) return puts("getattr failed"), NULL;
	pthread_attr_getstack(&at, &low, &size);
	pthread_attr_destroy(&at);
	printf("asked %zu KiB: at most 864 KiB %d, at least %d, local inside %d\n", (size_t)asked >> 10, size <= 864 << 10,
	       size >= ((size_t)asked < 256 << 10 ? (size_t)asked : 256 << 10), &here >= (char *)low && &here < (char *)low + size);
	return NULL;
}

int main(void) {
	static const size_t asked[] = { 64 << 10, 256 << 10, 2 << 20, 64 << 20 };
	for (int i = 0; i < 4; i++) {
		pthread_attr_t a;
		pthread_t thread;
		pthread_attr_init(&a);
		pthread_attr_setstacksize(&a, asked[i]);
		if (pthread_create(&thread, &a, told, (void *)asked[i])) return puts("create failed"), 1;
		pthread_join(thread, NULL);
		pthread_attr_destroy(&a);
	}
	return 0;
}
