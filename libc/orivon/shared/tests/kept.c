// The same calls in a program that asks for shared memory from its start: all of them share.
// build: fork
// flags: -pthread
#ifdef __wasm__
__attribute__((export_name("__orivon_shared_always"))) void __orivon_shared_always(void) {}
#endif
#include "refused.c"
