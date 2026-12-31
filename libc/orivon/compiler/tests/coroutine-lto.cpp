// The coroutines of coroutine-plain.cpp without optimisation under -flto, where the linker makes the code.
// build: eh
// flags: -O0 -flto -std=c++20
// native: -O2
#include "coroutine-plain.cpp"
