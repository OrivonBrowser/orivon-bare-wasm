// build: pic
// flags: -O2 -Wno-everything
// lib: jumper
// covers: f:dlopen f:dlsym
// A shared library whose own function calls setjmp loads and jumps. A loop in it that makes no call takes no signal, which signals/STATUS.md says.
#include <setjmp.h>
#include <stdio.h>
#ifdef LIB_jumper
static jmp_buf back;
__attribute__((noinline)) static void fail(int k) { if (k) longjmp(back, k); }
int tries(int n) { volatile int turns = 0; int got = setjmp(back); if (turns < n) { turns = turns + 1; fail(turns); } return got * 100 + turns; }
#else
#include <dlfcn.h>
int main(void) {
	void *h = dlopen("./jumper.so", RTLD_NOW); if (!h) { printf("not loaded: %s\n", dlerror()); return 1; }
	int (*tries)(int) = (int (*)(int))dlsym(h, "tries");
	printf("jumps %d %d\n", tries(0), tries(5));
	return 0;
}
#endif
