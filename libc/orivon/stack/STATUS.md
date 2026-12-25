# Running out of stack

A program is linked with its stack below its data (`scripts/wasm-ld`), so a recursion that goes too deep leaves the
memory, or the engine's stack for calls, and traps. Tests: `bash libc/test.sh stack`.

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| A recursion too deep in the first thread | full | The program ends by SIGSEGV, and a handler on an alternate stack runs, as on Linux. |
| siglongjmp out of that handler, build with fork | full | The program goes on where sigsetjmp was, again each time it overflows. |
| siglongjmp out of that handler, build with exceptions | limit | The handler runs, but a jump out of it ends the program by SIGSEGV. |
| A recursion too deep in another thread | limit | Small stacks are not guarded: an overflow writes into the heap unnoticed, and SIGSEGV comes only if the engine's stack ends. |
| Main stack of 8 MiB | full | 8 MiB of memory holds the frames, and so does each thread made with the default size. |
| Depth of calls in a page | limit | The engine ends recursion after some thousands of calls, 7000 for the smallest function, with SIGSEGV. |
| RLIMIT_STACK, `ulimit -s`, pthread_getattr_np | different | 8 MiB on a host with a large engine stack; 864 kB in a page, so a program guarding its recursion stops first. |

Binaryen's `--stack-check` costs about 3% on code that does little but call. It is not turned on: its bounds would have
to be set at every change of stack (signal stacks, contexts, threads), and nothing sets them.
