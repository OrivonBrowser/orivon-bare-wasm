# The everyday tools, unpatched

Recipes: `../term/<name>.sh`, and here `patch.sh`, `m4.sh`, `bc.sh`, `xz.sh`. Each fetches a pinned source and builds it with
this computer's compiler and with our library. `tests.sh <name> linux|host` runs the program's own tests on Linux in the
sandbox of `libc/test.sh`, then wholly inside the host; a count is of the tests that pass on Linux. `../term/use.sh` uses
make, bc, tar, coreutils, sed, grep and gawk step by step and compares each step.

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| coreutils 9.7 | different | Builds unpatched; 407 of the 466 tests that pass on Linux pass here, 53 skip and 6 differ. |
| sed 4.9 | full | Builds unpatched; 50 of 53 of its own tests pass, the rest skip for want of valgrind. |
| grep 3.12 | different | Builds unpatched with PCRE2; 71 of 73 pass. A pattern nested too deep ends it with a plain segmentation fault. |
| gawk 5.3.2 | different | Builds unpatched; 558 of 560 pass. Loadable extensions need the build with shared libraries, which was not made. |
| findutils 4.10.0 | full | Builds unpatched; 20 of 21 of its own tests pass. Its DejaGnu suites were not run. |
| diffutils 3.12 | different | Builds unpatched; 27 of 31 pass, 4 skip for want of a UTF-8 locale. `diff` trusts the zero size of a `/proc` file. |
| tar 1.35 | different | Builds unpatched; 179 of 204 pass, 23 skip. `--remove-files` with `-z` reports otherwise. |
| gzip 1.14 | full | Builds unpatched; 27 of 30 pass, 2 skip; `zless` and `zmore` need `less` and `more`. |
| xz 5.8.1 | full | Builds unpatched; 19 of 19 of its own tests pass. |
| make 4.4.1 | different | Builds unpatched; 112 of 129 test categories that pass on Linux pass. Most others call Perl; `load` needs shared libraries. |
| bison 3.8.2 | different | Builds unpatched; 140 of 172 of its tests that need no compiler or Perl pass; where ASCII has no `•`, it writes `*`, as on musl Linux. |
| flex 2.6.4 | full | Builds unpatched; all 44 scanners of its tests come out byte for byte as on Linux. |
| patch 2.8 | full | Builds unpatched; 46 of 47 of its own tests pass, 1 skips. |
| bc and dc 1.07.1 | full | Build unpatched and print what they print on Linux; a cross build takes `libmath.h` from a build for this computer. |
| m4 1.4.21 | full | Builds unpatched; all 242 of its checks pass. |

## What the failing tests show

- `tail -F` of coreutils polls, so it does not say that the folder of a removed file is gone.
- `sort` under `ulimit -n 7` runs out of descriptors (see below).
- A folder's size is 0, not 4096: `du --threshold` counts otherwise.
- `mkdir -p` below a working folder whose parent may not be searched fails.
- A hard link of a symbolic link does not keep the link's time (`cp -al`).
- `install --strip` needs `strip`.

## What differs for all of them

- With no `LANG` or `LC_ALL` set, text is taken as UTF-8, where glibc takes it as bytes.
- The folders the host opened take descriptors 3 to 5, so a program under `ulimit -n 7`, as two of `sort`'s tests run
  it, has three fewer.

## What was mended for them

- `IFTODT` of a whole mode gave `DT_UNKNOWN`, so `ls dir` printed the folder's name; a FIFO's `d_type` was unknown.
- The first `chdir` by a relative name in a new program failed after it had moved: `env -C`, `make -C`.
- `readlinkat` with an empty name on a link's own descriptor failed, so `tar x` could not set a link's mode.
- `rmdir` of `.` or `..` removed the folder.
- `link`, `symlink`, `readlink` and `realpath` of a name ending in a slash succeeded where Linux refuses.
- A time before 1970 was read a second late with nanoseconds that were not digits.
- A cross build's guesses about `chown` made `cp -a` of a link fail; `../term/config.site` answers them.

## Sources

The GNU server was out of reach, so the recipes name Ubuntu's copies of the same releases. Those of make and gawk come
without their manuals: the recipes leave `doc/` out.
