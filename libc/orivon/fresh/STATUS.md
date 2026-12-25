# What fresh programs needed

Each program tried is in the `fresh-*.md` beside this file; what was mended or stays is below.

| name | full or different or limit or needs orivon | the one sentence a developer reads |
|---|---|---|
| `CPU_ISSET` on a const set | full | Accepted with `-Wcast-qual -Werror`, as with glibc. |
| `iconv_open` with `//TRANSLIT`, `//IGNORE`, `ANSI_X3.4-1968` | different | As glibc for common letters and signs; other characters spell as `?`, where glibc knows more scripts. Without a suffix `*` is written. |
| `lseek` | full | A function and no macro, so a structure may have a member of that name. |
| `linux/mman.h`, `linux/memfd.h`, `linux/prctl.h` | full | A program that includes one compiles. |
| `std::array`, `std::string_view` iterators | full | Pointers, as with libstdc++. |
| Linking a library of the program's own | full | A configure test that declares a function with another type still links and loads. |
| A program's input from a pipe | full | Input of any size is read to its end. |
| C stack | limit | 8 MB; recursion that fits on Linux may need `-Wl,-z,stack-size=` here. |
| Working folder across `vfork` | full | A parent resolves names from its own folder, whatever its `vfork` child looked up, changed or ran. |
| `./configure` that refuses to be crossed | full | `ORIVON_CHECKS=run orivon-configure` runs its check programs on the host; `wasix-run` must be on `PATH`. |
| `configure` of autoconf 2.13 to 2.69 | full | `orivon-configure` gives these the target too. |
| `$OBJDUMP -t` in a configure | full | The kit answers the symbol table of an object; no other use of `objdump`. |
| Run path flags (`-Wl,-rpath -Wl,<folder>`, `-R<folder>`) | full | Left out, as a program here has no run path. |
| Standard input over 1 MiB in `wasix-run` | full | Read to its end. |
| `fork` together with C++ exceptions | limit | No build has both: CMake and ZNC do not build. |
| Computed gotos with more than one target | limit | The compiler for this target refuses them; a probe that folds them away passes all the same. |
| `config.guess` older than WebAssembly | limit | Run inside the host, such a configure needs `--build=wasm32-unknown-linux-musl`. |
| A program that `make` builds and then runs | limit | Cross building cannot run it (bc, gawk). |
| `<fpu_control.h>` | full | As on a Linux processor without x87 precision: the control word reads as default and writing it changes nothing. |
| `etext`, `edata` | different | Defined; constants linked before `etext` lie outside, so a pointer to one is not seen as static. |
| `errno` in C++ 98 | full | As on Linux. |
| `-U__wasi__` | full | A program that takes its Linux path this way keeps the headers. |
| `FE_UPWARD`, `FE_DOWNWARD`, `FE_TOWARDZERO` | different | Named; `fesetround` refuses them, as WebAssembly rounds to nearest only. |
| `kill` on the first program's parent | different | Signal 0 succeeds; any other signal is `EPERM`, as nothing is there to receive it. |
| `wasixcc -E`, `-M`, `-MM` | full | Preprocess only, without a warning, as gcc. |
| `main` in a static library | full | Links in every build. |
| `cmake` with `CMAKE_C_FLAGS`, checks that run | full | The build chosen with `ORIVON_BUILD` holds, and a check that forks answers as the program would. |
| `-Og`, `-O5` to `-O9` with fork | full | Link, as with gcc. |
