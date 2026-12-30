// build: eh
// covers: b:42
// _Unwind_ForcedUnwind ends a thread by a function of the program's own: the destructors on the stack run, a catch of a type does not take it, and the
// function is told of the end of the stack. A thrown exception that is not C++'s is caught by catch (...) alone.
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <pthread.h>
#include <unwind.h>

struct Says { const char *name; ~Says() { printf("~%s\n", name); } };

static _Unwind_Reason_Code stop(int version, _Unwind_Action actions, _Unwind_Exception_Class kind, _Unwind_Exception *, _Unwind_Context *, void *arg) {
  if ((actions & _UA_END_OF_STACK) == 0) return _URC_NO_REASON;
  printf("the end: version %d, forced %d, kind %d, %s\n", version, (actions & _UA_FORCE_UNWIND) != 0, kind == 0x4142434445464748, static_cast<const char *>(arg));
  pthread_exit(reinterpret_cast<void *>(9));
}

static _Unwind_Exception mine;
__attribute__((noinline)) static void inner() {
  Says s{"inner"};
  mine.exception_class = 0x4142434445464748;
  mine.exception_cleanup = [](_Unwind_Reason_Code, _Unwind_Exception *) { puts("cleaned up"); };
  _Unwind_ForcedUnwind(&mine, stop, const_cast<char *>("my word"));
  puts("never");
}
static void *thread(void *) {
  Says s{"outer"};
  try { inner(); } catch (const std::exception &) { puts("an exception?"); } catch (int) { puts("an int?"); }
  return nullptr;
}

static void *foreign(void *) {
  Says s{"thread"};
  try {
    try { Says i{"thrower"}; _Unwind_RaiseException(&mine); puts("never"); }
    catch (int) { puts("an int?"); }
  } catch (...) { puts("everything"); }
  puts("went on");
  return nullptr;
}

int main() {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  pthread_t t;
  void *r = nullptr;
  pthread_create(&t, nullptr, thread, nullptr);
  pthread_join(t, &r);
  printf("the thread's value: %ld\n", reinterpret_cast<long>(r));
  pthread_create(&t, nullptr, foreign, nullptr);
  pthread_join(t, &r);
  puts("done");
  return 0;
}
