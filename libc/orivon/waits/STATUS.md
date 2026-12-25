# Programs that wait

| name | state | what a developer reads |
|---|---|---|
| `fork` in a context made by `makecontext` (a Fiber) | full | As on Linux: the child goes on in the context and can switch to the others. |
| `vfork` in such a context | full | As on Linux. |
| a child that stops itself, waited for with `WUNTRACED` | full | As on Linux, also with other threads in the child. |
| `waitpid`, `wait`, `waitid` cut short by a signal of a thread, timer or process | full | `EINTR` without `SA_RESTART`, restarted with it, as on Linux. |
| passes named in `WASIXCC_WASM_OPT_FLAGS` in the build with fork | full | They run before asyncify, so a pass such as `--spill-pointers` changes what is saved and put back. |
| a thread made, or one that ends, around `vfork` | full | As on Linux. |
| a server on `0.0.0.0` and one on `::` with `IPV6_V6ONLY` at one port | full | As on Linux. |
| `setjmp` that is not jumped to, build with fork | different | It takes 10 to 30 microseconds, more the deeper the stack: the whole stack is saved each time. |
