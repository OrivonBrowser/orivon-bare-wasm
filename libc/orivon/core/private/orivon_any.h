/* Calling a function the program gave whatever type it was declared with: WebAssembly traps an indirect call of
   another type, where Linux's calling convention drops, ignores or leaves undefined what does not match.
   A type is written as a string, the result's letter and then each parameter's: v nothing (a result only),
   i int, p pointer, l long long, f float, d double. */
#ifndef ORIVON_ANY_H
#define ORIVON_ANY_H

#include <features.h>
#include <stdint.h>

typedef void (*__orivon_function)(void);

/* True when the function is declared with exactly this type, or when the host cannot say. */
hidden int __orivon_is(__orivon_function function, const char *type);
/* Calls a function of another type: a parameter the caller does not have is 0, one the function does not have is
   dropped, int and long long are converted, and a missing result is 0. `given` holds one word a parameter of
   `type`. An integer against a float cannot be converted: a line is printed and the program traps. */
hidden long long __orivon_call_as(__orivon_function function, const char *type, const long long *given);

#define ORIVON_ANY(function) ((__orivon_function)(function))
#define ORIVON_WORD(pointer) ((long long)(uintptr_t)(pointer))
/* `words` is the parenthesised compound literal of the same arguments that follow it. */
#define ORIVON_CALL(type, function, words, ...) \
  (__orivon_is(ORIVON_ANY(function), type) ? (function)(__VA_ARGS__) \
                                           : (__typeof__((function)(__VA_ARGS__)))__orivon_call_as(ORIVON_ANY(function), type, words))

#endif
