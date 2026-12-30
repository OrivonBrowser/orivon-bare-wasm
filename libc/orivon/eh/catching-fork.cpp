// The C++ library's half of top/unwind.c in the builds with fork and exceptions, as catching.cpp is in the others. Compiled as a program
// is, so apart from runtime.cpp, which holds what the compiler writes for a catch.
#include <unwind.h>

#include "cxa_exception.h"

extern "C" {
_Unwind_Exception *__orivon_in_flight(void);
__attribute__((weak)) void __orivon_end_caught(void *exception);

void *__orivon_catching(void *(*run)(void *), void *arg) {
  try {
    return run(arg);
  } catch (...) {
    _Unwind_Exception *exception = __orivon_in_flight();
    if (__cxxabiv1::__isOurExceptionClass(exception)) throw;
    // Not left on the list of those being handled: what ends the thread does not come back.
    __cxxabiv1::__cxa_get_globals()->caughtExceptions = nullptr;
    __orivon_end_caught(exception);
    __builtin_unreachable();
  }
}

void __orivon_throw(void *exception) { _Unwind_RaiseException(static_cast<_Unwind_Exception *>(exception)); }

extern const char __orivon_catches;
const char __orivon_catches = 1;
}
