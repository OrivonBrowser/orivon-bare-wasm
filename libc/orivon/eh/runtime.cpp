// The C++ runtime's half of exceptions in a build with fork. asyncify cannot unwind a function that holds a catch, so
// the compiler writes none: a call inside a try goes out as an import `invoke_<types>`, which the host answers with a
// function that catches the throw and says so through __orivon_threw, and the landing pad asks here what was caught.
// This takes the place of libc++abi's personality and of libunwind; the rest of libc++abi is used as it is.
#include <exception>
#include <unwind.h>

#include "cxa_exception.h"
#include "private_typeinfo.h"

__asm__(".globl __cpp_exception\n"
        ".tagtype __cpp_exception i32\n"
        "__cpp_exception:\n");

namespace {
thread_local _Unwind_Exception *in_flight;
thread_local int selector;

__cxxabiv1::__cxa_exception *header_of(_Unwind_Exception *exception) {
  return reinterpret_cast<__cxxabiv1::__cxa_exception *>(exception + 1) - 1;
}

// The landing pad's first value: the exception, or what Itanium's personality would hand it. The second, the clause
// that matched, is read with getTempRet0; 0 for a cleanup or a catch of everything.
void *match(int count, void *const *types) {
  using namespace __cxxabiv1;
  _Unwind_Exception *exception = in_flight;
  selector = 0;
  // The end of a thread is thrown too (top/unwind.c), and only a catch of everything takes it.
  if (!__isOurExceptionClass(exception)) return exception;
  __cxa_exception *header = header_of(exception);
  void *object = exception + 1;
  if (__getExceptionClass(exception) == kOurDependentExceptionClass)
    object = (reinterpret_cast<__cxa_dependent_exception *>(exception + 1) - 1)->primaryException;
  auto *thrown = static_cast<const __shim_type_info *>(header->exceptionType);
  header->adjustedPtr = object;
  for (int i = 0; i < count; i++) {
    if (types[i] == nullptr) break;
    // can_catch moves this to the base that is caught, and reads through it first where a pointer was thrown.
    void *adjusted = object;
    if (static_cast<const __shim_type_info *>(types[i])->can_catch(thrown, adjusted)) {
      header->adjustedPtr = adjusted;
      selector = static_cast<int>(reinterpret_cast<__UINTPTR_TYPE__>(types[i]));
      break;
    }
  }
  return exception;
}

[[noreturn]] void raise(_Unwind_Exception *exception) { __builtin_wasm_throw(0, exception); }
} // namespace

extern "C" {
// Set by __orivon_threw, read and cleared by the code round each invoke.
thread_local int __THREW__;

__attribute__((export_name("__orivon_threw"))) void __orivon_threw(_Unwind_Exception *exception) {
  in_flight = exception;
  __THREW__ = 1;
}

// Called by the host when a throw left the program's first function or a thread's: nothing catches it.
__attribute__((export_name("__orivon_uncaught"))) void __orivon_uncaught(_Unwind_Exception *exception) {
  __cxxabiv1::__cxa_begin_catch(exception);
  std::terminate();
}

// For catching-fork.cpp, and the word that takes it into every program that catches.
_Unwind_Exception *__orivon_in_flight(void) { return in_flight; }
extern const char __orivon_catches;
__attribute__((used)) static const char *const ends = &__orivon_catches;

int getTempRet0(void) { return selector; }
int llvm_eh_typeid_for(const void *type) { return static_cast<int>(reinterpret_cast<__UINTPTR_TYPE__>(type)); }
void __resumeException(_Unwind_Exception *exception) { raise(exception); }
int __gxx_personality_v0(...) { return 0; }

_Unwind_Reason_Code _Unwind_RaiseException(_Unwind_Exception *exception) { raise(exception); }
void _Unwind_Resume(_Unwind_Exception *exception) { raise(exception); }
void _Unwind_DeleteException(_Unwind_Exception *exception) {
  if (exception->exception_cleanup != nullptr) exception->exception_cleanup(_URC_FOREIGN_EXCEPTION_CAUGHT, exception);
}

// __cxa_find_matching_catch_<clauses + 2>, one for each count of clauses a landing pad can have.
#include "matching.inc"
}
