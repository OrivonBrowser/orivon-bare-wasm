# Terminal programs, unpatched

Each recipe in this folder fetches a pinned source, builds it for this computer and for the host, and says what was
run. "Not run" means no result is claimed. bash's numbers are from `bash-tests.sh` (its `tests/run-*`, on Linux in the
sandbox of `libc/test.sh` and on the host); line editing, history, completion and jobs are `interactive.sh`.

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| bash 5.3 | different | Builds unpatched; most of its own tests print what Linux prints, and the differences are listed below. |
| GNU readline 8.3 | different | Builds unpatched into bash; its own `rlptytest` example does not build. |
| ncurses 6.5 | different | Builds unpatched with common terminal descriptions built in; its test programs were not run. |
| coreutils, sed, grep, diffutils, findutils, gawk, make, tar, gzip, xz | different | Build unpatched and run; `../term-tools/STATUS.md` has the counts. |
| zstd, install, rsync | limit | No recipe in this folder; rsync's is in `../serve-net/`. |

## What differs in bash

- A file has no access time of its own, so `test -N` answers false after a write.
- A path that is not UTF-8 is refused with `EINVAL` where Linux answers `ENOENT`.
- `read -t` with a timeout of about a millisecond may take only part of a line: each byte is one call to the host.
- Some system error texts are the C library's ("Not a tty"), not glibc's.
- The tests that call `locale` or `hexdump`, or use a Big5 locale, need what no recipe builds yet.

## What the programs needed

- `wasixcc` puts `-lc` before a program's objects, so a program that defines a C library name clashes with it.
  `wasm-ld` here moves the leading libraries after the objects, and those names are weak in the library. The toolchain's
  scripts are where the order belongs.
- A program with its own `malloc` that does not zero memory crashed at its first cancellation point: the first thread's
  record is now cleared.
