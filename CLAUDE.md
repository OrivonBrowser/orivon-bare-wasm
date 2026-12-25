# orivon-bare-wasm: agent operating instructions

1. **Written as if public.** No private repository, person, partner app, plan or lane name in a file or a commit message, and no path of a machine.
2. **A patch may only teach a source that WASIX exists.** It never changes what an add-on does to make a test pass. Guard it (`#if defined(__wasi__)`), keep it small, and say in its message what it stands for.
3. **A check is never weakened.** An add-on's own test that fails is recorded with its reason, never skipped in silence.
4. **Where there is no answer, say so**: `UV_ENOSYS`, `ENOTSUP`, a named line. Never a guess.
5. **`deps.json`, `INTERFACES.md`, `README.md` and `scripts/` are edited only when merging.** Everything else has one owner at a time.
6. ASCII prose; docs say how it works now, never how it got here. Code is C, shell and JavaScript as the source beside it.
7. A stand-in prints its name when it runs.
