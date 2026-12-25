/* WebAssembly keeps no return address a program can read. Included by flag, the builtin answers none, as where no caller can be
 * found. */
#ifndef ORIVON_COMPAT_RETURN_ADDRESS_H
#define ORIVON_COMPAT_RETURN_ADDRESS_H
#define __builtin_return_address(level) ((void *)0)
#endif
