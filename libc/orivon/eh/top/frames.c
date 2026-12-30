// What <unwind.h> tells of a stack's frames, for programs that print their own. A WebAssembly program cannot see its frames, so there are
// none, as backtrace() of <execinfo.h> says: _Unwind_Backtrace calls nobody and answers that the stack has ended.
#include <stddef.h>
#include <stdint.h>

#define END_OF_STACK 5

int _Unwind_Backtrace(int (*each)(void *, void *), void *arg)
{
	return END_OF_STACK;
}

uintptr_t _Unwind_GetCFA(void *context)
{
	return 0;
}

uintptr_t _Unwind_GetIPInfo(void *context, int *before)
{
	*before = 0;
	return 0;
}

void *_Unwind_FindEnclosingFunction(void *pc)
{
	return NULL;
}

uintptr_t _Unwind_GetDataRelBase(void *context)
{
	return 0;
}

uintptr_t _Unwind_GetTextRelBase(void *context)
{
	return 0;
}
