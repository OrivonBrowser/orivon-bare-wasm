// What a program that links -latomic calls: an atomic of 24 bytes, which no machine does in one instruction.
// flags: -latomic -Wno-atomic-alignment
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

typedef struct { long long a, b, c; } Three;
static _Atomic Three value;

static void *bump(void *unused) {
    for (int i = 0; i < 2000; i++) {
        Three old = atomic_load(&value), next;
        do next = (Three){old.a + 1, old.b + 2, old.c + 3};
        while (!atomic_compare_exchange_weak(&value, &old, next));
    }
    return unused;
}

int main(void) {
    pthread_t threads[4];
    atomic_store(&value, ((Three){0, 0, 0}));
    for (int i = 0; i < 4; i++) pthread_create(&threads[i], 0, bump, 0);
    for (int i = 0; i < 4; i++) pthread_join(threads[i], 0);
    Three end = atomic_exchange(&value, ((Three){7, 8, 9}));
    Three now = atomic_load(&value);
    printf("sums %lld %lld %lld, now %lld %lld %lld\n", end.a, end.b, end.c, now.a, now.b, now.c);
    return 0;
}
