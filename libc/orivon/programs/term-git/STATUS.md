# git, editors, multiplexers and process viewers, unpatched

Each recipe in this folder fetches a pinned source and builds it with no patch of its own, for this computer and for the
host (`recipe.sh [linux] [wasm]`; `libevent.sh` and `ncurses.sh` first). The host is run in plain Node
(`scripts/wasix-run.mjs`), not in a tab. Linux runs are inside the sandbox of `libc/test.sh`.

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| git 2.51.0 | full | Builds unpatched; of 1012 test scripts that pass on Linux, a sample run on the host passes. |
| Vim 9.1 | different | Builds unpatched and works; recursion past about 100 to 200 levels crashes it, and it takes hundreds of MB. |
| less 668 | full | Builds unpatched; paging, search, shell commands and pipes work. |
| nano 8.4 | full | Builds unpatched; editing, search and saving work. |
| ncurses 6.5 | full | Builds unpatched; its test programs draw the same screens as on Linux. |
| tmux 3.5a | full | Builds unpatched with libevent; panes, windows, detach and its regression scripts work. |
| GNU screen 5.0.1 | full | Builds unpatched; windows, detach and commands to a detached session work. |
| htop 3.4.1 | different | Builds unpatched and shows and signals the family's processes; CPU and memory figures are the host's. |

## Test numbers

Numbers of the runs, host against Linux on this computer:

- git `t/`: 1012 of 1012 scripts end with 0 on Linux (built without Perl, HTTP and Python). On the host 74 of a sample of 121
  were run (the rest take too long on a busy computer): 73 pass, 2158 subtests and more. `t0005` failed two subtests
  before 0442 and passes with it; `t5328` fails one because the host's folder has no `perl`.
- Vim `src/testdir`: every second test file, 148 of 295. 125 pass on Linux, 117 of them on the host. Of the eight:
  `test_eval_stuff` (recursion), `test_cmdline`, `test_startup` and `test_regexp_utf8` (memory past 2 GB), and one
  check each in `test_digraph`, `test_search_stat`, `test_termencoding` and `test_visual`, which compare a terminal's
  screen or count within a time limit.
- tmux `regress/`: 26 of 30 scripts pass on Linux. The same 26 pass on the host, one of them (`capture-pane-hyperlink.sh`)
  only where `/bin/sh` is dash, since it needs a `sh` whose `echo` reads escapes.
- ncurses `test/`: all build; the ones compared on a terminal (about 50) draw the same screen, random ones aside.
- GNU screen's two unit tests do not link on Linux either, so none is counted. less, nano and htop ship no runnable test
  in their release: each was used on a terminal for what it is for.

## Differences and limits

- Recursion is bounded by the engine's call stack, not by the program's stack size. A C function calling itself goes
  past 50000 levels; an interpreter with large frames, such as Vim's, stops much sooner (`Maximum call stack size`,
  delivered as SIGSEGV). A tab's Worker has a smaller stack than Node's.
- Vim on the host takes 300 MB to start and over 1 GB for some commands, where Linux takes 12 MB: about half is the
  engine compiling its large functions (measured with and without the optimising tier).
- A process that leaves a daemon behind (tmux, screen) keeps the whole run of `wasix-run` alive until the daemon ends.
- On the host a symbolic link made outside the program, in the folder it is given, reads as a plain file without its mode.
- htop needs the Linux platform of its `configure` (the recipe passes the triple) and kernel headers (GAPS).
- tmux's `config.sub` is older than WASI, so its recipe names a Linux triple too.

## Mended for these programs

- `IFTODT` answered `DT_UNKNOWN` for a whole mode, so `ls DIR` printed the folder's name (0440).
- `execv` and `execl` ignored the program's `environ`, so a `setenv` or a new environment was lost: tmux's panes had no
  `TMUX` (0441).
- A default signal action reached through the library (the signal waited while blocked, or a handler raised it again)
  ended the program by SIGABRT, not by the signal: git's `t0005` (0442).
- After `chdir("..")`, removing the folder left made every relative path fail (0443): ten tests of Vim's completion
  file.
- The test runner no longer crashes when another program removes a file in the same folder as it starts.
