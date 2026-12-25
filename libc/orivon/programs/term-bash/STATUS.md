# Shells, unpatched

bash 5.3 with GNU readline, dash 0.5.12, zsh 5.9 and the ash of BusyBox 1.36.1, built with no patch of their own.
Recipes: `../term/bash.sh`, `dash.sh`, `zsh.sh`, `ash.sh`. Tests: `../term/bash-tests.sh` and `interactive.sh`,
`zsh-tests.sh`, `ash-tests.sh ash|dash`.

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| bash 5.3 | different | 77 of its 86 tests print what Linux prints; line editing, history, completion, job control and resize work as on Linux. |
| dash 0.5.12 | different | 221 of the 225 ash tests it passes on Linux pass here. |
| zsh 5.9 | different | 52 of the 58 test files that pass on Linux pass, and one segfaults on a tied parameter; start it with `ORIVON_CALL_CASTS=1`, or its line editor crashes. |
| BusyBox ash 1.36.1 | different | 311 of the 315 tests it passes on Linux pass here. |
| Folders at descriptors 3 and up | different | A script finds 3 to 6 open, so `ulimit -n 6` and tests for a closed descriptor behave differently. |
| `/proc/PID/comm` of a script | full | The script's name, as on Linux. |
| File names that are not UTF-8 | different | Refused with `EINVAL`. |
| `cd .` after the folder was renamed | full | bash and dash answer as on Linux. |
| A signal to a loop that makes no system call | different | `trap` does not run and the signal ends the shell. |
| Bytes above 127 in the C locale | different | zsh shows them as `U+DF80` to `U+DFFF`, as the C library does. |
| `vfork` and signals | full | A child's signal actions and mask stay its own, and what is sent to the parent meanwhile reaches the parent's handler. |
| `setpgid` into an ended process's group | full | The group lasts until its members are waited for, so a pipeline's next part joins it. |
| `IFTODT` of a whole mode | full | `ls dir` lists the folder's contents. |
| `fnmatch` with a backslash in a bracket | full | `[a\\-c]` matches `-`, as glibc reads it. |
| Read or write on a descriptor not open for it | full | Fails with `EBADF`. |
| zsh `D04parameter` in one run | different | zsh built without mmap reads memory it never set, on Linux too (valgrind), so one case may fail in the whole file. |
| speed of loops that start programs | limit | A fork and exec takes about 25 ms (Linux about 1): ash's `many_ifs` starts thousands and takes over a minute. |

## Tests not run or not comparable

bash's tests that need `locale`, `hexdump`, loadable builtins or a Big5 locale; 6 zsh files that fail in the Linux
sandbox too (no terminal, no other user, modules not built); the ash tests that need bash-only syntax under dash.

## Recipes

None needs a workaround. `dash` has no tests of its own.
