// What a program that shares memory carries, linked only into one that names what shares (shm_open, sem_open, shmat). An
// object of its own, so that no other program has any of it.
#include <wasi/api.h>

#if defined(__wasm_exception_handling__) || defined(__PIC__)
// The host rewrites the program to reach the arena before it starts: without fork its stack cannot be unwound later, and
// one that loads libraries holds the whole C library, so the host reads its code for who calls what shares.
__attribute__((export_name("__orivon_shared"))) void __orivon_shared(void) {}
#else
// With fork the program takes the arena when it first maps something shared, its stack unwound and rewound in the
// rewritten module. The export says so.
__attribute__((export_name("__orivon_shared_later"))) void __orivon_shared(void) {}

// proc_fork's "copy the memory" argument that asks for the arena instead.
#define SHARE_MEMORY 2

// Called before the first thread starts: a program whose other threads run can no longer be moved, so one that may come
// to share is moved now, and one that never starts a thread only when it shares.
__attribute__((__visibility__("hidden"))) void __orivon_share_before_threads(void) {
  __wasi_pid_t none;
  __wasi_errno_t error;
  // A thread that was joined may not have left the host yet; the count only ends the wait.
  for (int tries = 0; (error = __wasi_proc_fork((__wasi_bool_t)SHARE_MEMORY, &none)) == __WASI_ERRNO_BUSY && tries < 100000; tries++)
    (void)__wasi_sched_yield();
}
#endif
