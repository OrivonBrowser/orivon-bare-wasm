/* The names a Linux linker gives the ends of a program's parts, which some programs take to ask whether a pointer is in
 * static memory. wasm-ld gives none. This one is among the constants: literals linked before it answer "no", which only
 * costs such a program a copy. */
const char etext = 0;
