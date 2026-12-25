// What a program that shares memory exports, so that the host rewrites it before it starts. An object of its own: only
// what links it gets the arena from the start.
__attribute__((export_name("__orivon_shared"))) void __orivon_shared(void) {}
