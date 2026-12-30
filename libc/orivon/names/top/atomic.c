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

/* Sixteen bytes are no instruction either: the calls a compiler makes by their size, under the same locks as the ones above. */
typedef unsigned __int128 u128;
#pragma redefine_extname load16 __atomic_load_16
#pragma redefine_extname store16 __atomic_store_16
#pragma redefine_extname exchange16 __atomic_exchange_16
#pragma redefine_extname compare16 __atomic_compare_exchange_16
u128 load16(const volatile void *object, int order) {
    u128 v;
    load_any(16, object, &v, order);
    return v;
}
void store16(volatile void *object, u128 v, int order) { store_any(16, object, &v, order); }
u128 exchange16(volatile void *object, u128 v, int order) {
    u128 old;
    exchange_any(16, object, &v, &old, order);
    return old;
}
_Bool compare16(volatile void *object, void *expected, u128 desired, int success, int failure) {
    return compare_any(16, object, expected, &desired, success, failure);
}
/* fetch_x answers what was there, x_fetch what is there now. */
#define OPERATION(x, result) \
    u128 __atomic_fetch_##x##_16(volatile void *object, u128 v, int order) { \
        _Atomic int *l = lock(object); \
        u128 old, a, b = v; \
        memcpy(&old, (const void *)object, 16); \
        a = old; \
        u128 now = result; \
        memcpy((void *)object, &now, 16); \
        unlock(l); \
        return old; \
    } \
    u128 __atomic_##x##_fetch_16(volatile void *object, u128 v, int order) { \
        u128 a = __atomic_fetch_##x##_16(object, v, order), b = v; \
        return result; \
    }
OPERATION(add, a + b)
OPERATION(sub, a - b)
OPERATION(and, a & b)
OPERATION(or, a | b)
OPERATION(xor, a ^ b)
OPERATION(nand, ~(a & b))
