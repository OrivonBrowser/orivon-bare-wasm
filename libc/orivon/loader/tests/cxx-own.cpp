// As cxx, with a C++ library of its own in each shared library, as a project that links -lc++ into them has it.
// build: pic
// flags: -std=c++17 -Wl,-E
// lib: one two life
// libflags: -lc++ -lc++abi -lunwind
// limit: 90
// covers: f:dlopen f:dlsym f:dlclose
#include "cxx.cpp"
