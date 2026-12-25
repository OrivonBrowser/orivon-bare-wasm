# Real programs in an app tab

`build.sh` builds the small set; Orivon's `test/node-runtime/e2e-wasix-real-programs.test.ts` and
`e2e-wasix-daily-programs.test.ts` use the programs in a tab (opt-in, `WASIX_PROGRAMS`). tmux, Redis, nginx, Python and
PostgreSQL come from the recipes of the other folders.

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| bash, vim, less | full | Prompt, history, jobs, traps, scripts and a new window size work on the site's terminal as on Linux. |
| git | limit | Gives Linux's hashes, but a site makes 100 file calls a second: adding 2000 files takes 13 minutes. |
| curl | full | Fetches from a server of the computer or of the same site, under the site's grant. |
| tmux | different | Sessions, panes, detach and attach work inside one program; another program of the page does not see them. |
| Python | full | Files, child processes, threads and asyncio over loopback behave as on Linux. |
| Redis | full | Commands, expiry, Lua, BGSAVE, AOF and a restart that loads everything work as on Linux. |
| nginx | different | Serves the page and curl with two workers; `nginx -s` from another program of the page cannot signal it. |
| PostgreSQL | different | initdb, a server, two clients and a fast restart work; a restart after a killed server fails once on its lock file. |
| SQLite in WAL mode | different | Two processes, or two programs of the page, write one database; its source must be built without `__wasi__`. |
| Killing a program | different | `kill('SIGKILL')` ends every process the program started, where Linux leaves its children; nothing is left behind. |
| A server program | limit | A site holds 64 sockets, which a page and a server program in it share. |
| Links a program makes | full | A link just made is read as a link at once. |
| Loopback ports | different | A program reaches 127.0.0.1 only on ports the manifest names, so another port answers EACCES, not ECONNREFUSED. |
| Recursion on threads | limit | The browser's call stack is smaller than Node's; very deep recursion ends the program. |

## Times, Linux x86-64, Electron 44, a 4-core machine also busy building

| what | in a tab | `wasix-run` |
|---|---|---|
| `bash -c true` | 0.3 s | 2.7 s (compiles each time) |
| 1000 `stat` calls from bash | 10 s | 9.5 s, with writing the files |
| 2000 files written by bash | 65 s | not measured apart |
| `git init`, `add`, `commit` of 2000 files | 768 s | 116 s |
| `git status` over 2000 files | 47 s | 6 s |
| PostgreSQL `initdb` | 155 s | 44 s |

## What the builds needed (no source is patched)

- SQLite takes `__wasi__` to mean no WAL and dot-file locks: `build.sh` takes the name away after the system headers.
- OpenSSL: `no-pic` and `no-engine`.
