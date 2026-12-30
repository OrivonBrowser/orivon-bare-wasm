# A function called otherwise than it is defined

Old C calls functions it knows little about: `extern int foo();`, no declaration at all, `void tputs()` where the library's returns an `int`, two files that disagree.
Linux passes such a call. WebAssembly has a type for each function and refuses every other. These are the rules by which such a call runs here,
whether it names the function (`scripts/fit-calls`, at the link) or goes through a pointer (the host, `casts-stubs.ts`). They are what a 32-bit Linux
does, as `long` and pointers are 32 bits here too, wherever that does not depend on what lay on the stack before.

| The call | What the function sees |
|---|---|
| gives more arguments than it takes | the first ones; the others are dropped |
| gives fewer | 0 for each that is missing (on Linux whatever lay there) |
| gives 64 bits for 32 | the low half |
| gives 32 bits for 64 | the number, with zeros above |
| gives a `double` for a `float`, or a `float` for a `double` | its low half, or its bits with zeros above: not the same number, as on Linux |
| gives an integer for a floating-point number, or the other way round | the bits, by the same rule: another number, and the linker says so |
| wants no result | it is dropped |
| wants one that is not there | 0 |
| wants a result of another size | integers as above; an integer for a floating-point number as above; between `float` and `double` the number, converted |
| gives arguments to a function with `...` that it does not know to be one (`int foo();`, or no declaration) | all of them, where `va_arg` looks |

What stays an error of the link, with both files named: a value that has no other form (`__m128`, `externref`), against anything else.

What nobody can see, as both sides have one type: a structure given by value where a pointer or a number is taken, and a function declared with `...` and
defined without. Linux does not make sense of the first either. The second loses its arguments here: give the function its own declaration.

| In | What is done |
|---|---|
| `scripts/clang-declared` | An object names the functions it calls without knowing their parameters, and those with `...` that it defines |
| `scripts/wasm-ld` | Asks `fit-calls` where the linker finds two types, or cannot look |
| `scripts/fit-calls` | Gives each object that calls a function otherwise a copy, in which the call goes to a function that converts it. A pointer to the function stays the one everybody sees |

`tests/` holds the pairs, each by name and through a pointer (`libc/test.sh declared`; `defined/` has the functions they call); `links.sh` the shapes a link may have.
