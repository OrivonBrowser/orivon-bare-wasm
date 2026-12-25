# Perl, Lua, Guile and w3m, unpatched

Recipes here: `perl.sh`, `lua.sh`, `guile.sh`, `w3m.sh`, each `linux|wasm|test-linux|test-host` (`lua.sh specs` runs
luaposix's specs on both, `lua.sh test-sockets` luasocket's tests, `guile.sh gc` the collector's test). They use
`../lang2/common.sh`; `bdwgc.sh` builds the collector. Sources are pinned and not committed.

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| Perl 5.40.3 with threads | full | It builds unpatched and passes 940 of 948 files of its own suite that were run; the eight others are the rows below. |
| A signal while a program only computes | limit | A handler runs at the program's next system call, so `alarm` does not stop a loop that makes none. |
| `$0` in `ps` | different | Assigning `$0` does not change what `ps` and `/proc` show. |
| `/dev/stdin`, `/dev/stdout`, `/dev/stderr` | different | They are not symbolic links into `/proc/self/fd`, so `ls -l /dev` and `stat` disagree about them. |
| `fesetround` | different | WebAssembly rounds to nearest only, and `FE_UPWARD` and its kind are not defined. |
| Unix socket addresses in Perl | different | `Socket::unpack_sockaddr_un` wants the whole structure, as it does wherever `__linux__` is not defined. |
| Lua 5.4.7 and luasocket | full | As on Linux, but `os.setlocale` accepts any name. |
| luaposix 36.3 | full | Its specs answer as on Linux, but directory link counts are 1, as on btrfs. |
| Boehm collector (bdwgc) | full | `gctest` passes when the program is built with `--spill-pointers`. |
| Boehm collector with threads | limit | The collector refuses to build with threads on WebAssembly, so a program that collects runs with one thread. |
| Guile 3.0.10 | different | With `ORIVON_CALL_CASTS=1` it runs; its suite passes 42,253 cases here, against 44,039 with none failing on Linux. |
| w3m 0.5.3 | limit | Pages and its screen are as on Linux; search and typed URLs need `ORIVON_CALL_CASTS=1`, or w3m ends by SIGSEGV. |

## Perl

- The suite runs the folders of `AREAS` in `perl.sh`. Linux here: 2899 files, 1 fails (`lib/perl5db.t`).
- `perl.sh test-host` counts a file as failed when a warning is the first thing it prints, and tests running side by
  side on the host can pick the same temporary file name, since each run's process numbers start alike. Run a file
  alone before believing either.
- Not passing: `ualarm`, `op/sigdispatch`, `re/pat`, `re/pat_thr` (signals during computing), `op/magic`,
  `threads/join` (`$0`), `ExtUtils/Embed` (needs a compiler), `POSIX/iv_const` (rounding modes); `re/anyof` passes alone, in over 600 s on a loaded
  machine. On the merged library of 23 December `op/stat` and `Socket/sockaddr` pass.

## A link without -O

A program built for `fork` whose link line has no `-O` gets large frames from wasm-opt, and recursion ends early with
`Maximum call stack size exceeded`. Linking with `-O2` mends it (`lua-build.sh`, `../lang2/wcc`).

## The collector

bdwgc finds pointers only in memory and takes the stack to lie below the program's data, where `scripts/wasm-ld` puts
it.

Threads are not ported. It would take: a port of the collector's `pthread` half (`gcconfig.h`) that stops threads by
a signal; `ORIVON_PREEMPT=1`, so that a thread that only computes takes it; and pointers held in locals written to the
stack at loop heads too, where `--spill-pointers` covers calls only and the preemption check is added later, by the host.

## Guile and w3m

- Guile: start it with `ORIVON_CALL_CASTS=1`, as it stores functions of several types behind one pointer type. The
  suite was run with `.go` files cross-compiled by the native build, without `system/base/target.go`: cross-compiled,
  it takes the word size of the building computer, and `compile` then writes objects this Guile cannot load.
  Of 152 failing or erring cases about 76 look for documentation strings that are not installed. Also: 4 `sendfile`
  cases get "File too large", `procedure->pointer` needs a program linked for dlopen, and `ftw.test` and
  `suspendable-ports.test` read the build folder by its path on this computer and stop the run.
- w3m: `-dump` of pages from files, stdin and HTTP, `-dump_source`, `-dump_head` and the screen on a terminal (paging,
  search, a change of size, leaving) print what Linux prints. A link of the collector with the stack above the data
  divides by zero in the first page. The linker needs `--allow-multiple-definition`, since w3m and a static ncurses
  both define `LINES` and `COLS`.
