# Loading libraries

What `dlopen` and its family do is in `../modules/STATUS.md`. The tests here hold the loader to Linux:

| Test | What it looks at |
|---|---|
| `scopes` | Where a name is looked for: `RTLD_LOCAL`, `RTLD_GLOBAL`, `RTLD_DEEPBIND`, `RTLD_NEXT`, `RTLD_NOLOAD`, `RTLD_LAZY` and `RTLD_NOW`, the first definition of a function and of data, `dlerror` |
| `needed` | Libraries that need others, and the order of constructors and destructors |
| `unload` | What a library's last `dlclose` does, with threads, `fork`, `atexit` and keys |
| `plugins` | 60 plugins opened and closed again and again: the memory and the table stay as large. `ROUNDS=<n>` for more |
| `cxx`, `cxx-own`, `cxx-in-c` | C++ libraries that take the program's C++ library, that bring their own, and in a C program |

What differs: a destructor of a library (`__attribute__((destructor))`) and what it gave `atexit` run in one order, the last first; glibc runs the
destructors first when a library is closed, and last when the program ends.
