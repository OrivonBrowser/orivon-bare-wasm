# Starting a program from the site (`child_process`), for a WASIX program

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| stdio entries past stderr, 'pipe' and 'overlapped' | different | A socket pair, as on Linux; for a program built with the published library an unused number 3 to 5 holds one of its starting folders instead of being closed. |
| stdio 'ipc' | different | Node's JSON lines over `NODE_CHANNEL_FD`; `serialization: 'advanced'` is spoken as JSON, and `send` cannot pass a handle. |
| stdio file descriptor or stream | different | The bytes are carried through the parent, so the program sees a socket it cannot seek rather than the file. |
| stdio 'inherit' past stderr | different | The number is left as it was, as for 'ignore': the site has no descriptor there to hand down. |
| detached, process.kill(-pid) | full | The child leads a session and its whole group hears the signal. |
| ref, unref | full | As in Node. |
| uid, gid | full | The program's own ids are taken; any other fails with `EPERM`, as for an ordinary user on Linux. |
| shell | different | The site's program at that path (`/bin/sh` by default) runs it; without one a built-in shell with stdin, stdout and stderr only. |
| argv0, windowsHide, windowsVerbatimArguments | full | As Node on Linux. |
| child[Symbol.dispose] | full | Ends the child with `SIGTERM`. |
| kill of a stopped child | full | A fatal signal ends it at once. |
| spawnSync, execFileSync | different | Work in a Worker or a page of a cross-origin isolated site; descriptors past stderr are refused. |
| errors ENOENT, EACCES, E2BIG, EPERM | full | As Node gives them. |
| error ENOEXEC | different | Arrives as the child's 'error' event, after the call has returned. |
| preview1 and WASI 0.2 programs, built-in shell | limit | Three descriptors and no 'ipc' channel; asking for more fails the child and says so. |
