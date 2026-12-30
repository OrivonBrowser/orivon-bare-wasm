// The cache calls of <sys/cachectl.h>: WebAssembly has no instruction cache a program could flush, so they succeed and do nothing.
#include <sys/cachectl.h>

int cachectl(void *addr, int bytes, int cache) { return 0; }
int cacheflush(void *addr, int bytes, int cache) { return 0; }
int _flush_cache(void *addr, int bytes, int cache) { return 0; }
