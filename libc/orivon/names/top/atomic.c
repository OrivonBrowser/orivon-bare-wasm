/* The calls -latomic answers: an atomic of a size the machine cannot do in one instruction. Linux's compilers name them
 * __atomic_load and so on, which clang keeps for itself in C, so each is written under another name and renamed. An object is
 * guarded by one of a few locks its address picks. */
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#pragma redefine_extname load_any __atomic_load
#pragma redefine_extname store_any __atomic_store
#pragma redefine_extname exchange_any __atomic_exchange
#pragma redefine_extname compare_any __atomic_compare_exchange
#pragma redefine_extname lock_free_any __atomic_is_lock_free

#define LOCKS 16
static _Atomic int locks[LOCKS];

static _Atomic int *lock(const volatile void *object) {
    _Atomic int *l = &locks[((uintptr_t)object >> 4) % LOCKS];
    int free_ = 0;
    while (!__c11_atomic_compare_exchange_weak(l, &free_, 1, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) free_ = 0;
    return l;
}
static void unlock(_Atomic int *l) { __c11_atomic_store(l, 0, __ATOMIC_RELEASE); }

// fork: no object is half written in the copy, and the child's locks are free.
void __orivon_atomic_atfork(int who) {
    for (int i = 0; i < LOCKS; i++) {
        if (who < 0) lock((void *)(uintptr_t)(i << 4));
        else unlock(&locks[i]);
    }
}

void load_any(size_t size, const volatile void *object, void *into, int order) {
    _Atomic int *l = lock(object);
    memcpy(into, (const void *)object, size);
    unlock(l);
}
void store_any(size_t size, volatile void *object, void *from, int order) {
    _Atomic int *l = lock(object);
    memcpy((void *)object, from, size);
    unlock(l);
}
void exchange_any(size_t size, volatile void *object, void *from, void *old, int order) {
    _Atomic int *l = lock(object);
    memcpy(old, (const void *)object, size);
    memcpy((void *)object, from, size);
    unlock(l);
}
_Bool compare_any(size_t size, volatile void *object, void *expected, void *desired, int success, int failure) {
    _Atomic int *l = lock(object);
    _Bool same = !memcmp((const void *)object, expected, size);
    if (same) memcpy((void *)object, desired, size);
    else memcpy(expected, (const void *)object, size);
    unlock(l);
    return same;
}
_Bool lock_free_any(size_t size, const volatile void *object) {
    return (size == 1 || size == 2 || size == 4 || size == 8) && (uintptr_t)object % size == 0;
}
