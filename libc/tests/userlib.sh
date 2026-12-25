#!/bin/bash
# userlib.sh <folder>: a function of a program's own library, declared with another type and linked, as configure checks
# for one. Each build must still give a program that loads.
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd); cd "$1"
printf 'int f(const char *a, int b) { return a[0] + b; }\n' > lib.c
printf '#include <stdio.h>\nchar f();\nint main(int c, char **v) { if (c > 9) return f(); puts("linked"); return 0; }\n' > check.c
wasixcc -O1 -c lib.c -o lib.o && llvm-ar rcs libuser.a lib.o
for how in 'WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=yes' 'WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no'; do
  for named in '-L. -luser' 'libuser.a'; do
    # shellcheck disable=SC2086
    env $how wasixcc -O1 check.c $named -o check.wasm
    [ "$(timeout -k 5 30 bash "$root/scripts/run.sh" check.wasm)" = linked ] || { echo "FAIL $how $named"; exit 1; }
  done
done
# An object a makefile names .lo, and C++ sources that ask for no exceptions of their own in a build that has them.
cp lib.o lib.lo
printf 'int f(const char *, int);\nint main() { return f("a", -97); }\n' > m.c
env WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no wasixcc -O1 m.c lib.lo -o lo.wasm
printf '#include <cstdio>\nint main() { try { throw 1; } catch (int e) { printf("caught %%d\\n", e); } }\n' > t.cpp
env WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no wasix++ -c t.cpp -o t.o
env WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no wasix++ -fno-exceptions t.o -o t.wasm
[ "$(timeout -k 5 30 bash "$root/scripts/run.sh" t.wasm)" = 'caught 1' ] || { echo "FAIL -fno-exceptions link"; exit 1; }
# The flags of a hardened makefile, which a build with fork takes.
printf '#include <stdio.h>\nint main() { puts("ok"); return 0; }\n' > p.c
env WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no WASIXCC_RUN_WASM_OPT=yes wasixcc -fPIE -pie -Wl,-z,relro -Wl,-z,now p.c -o p.wasm
[ "$(timeout -k 5 30 bash "$root/scripts/run.sh" p.wasm)" = ok ] || { echo "FAIL -pie"; exit 1; }
# A shared library in a build with fork that the driver cannot make is refused with what to set.
said=$(env WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no wasixcc -shared lib.o -o lib.so 2>&1) && { echo "FAIL -shared in a build with fork"; exit 1; }
case $said in *'WASIXCC_PIC=yes'*) ;; *) echo "FAIL -shared says: $said"; exit 1 ;; esac
# --version names clang on its first line, and stays quiet where only that line is read.
case $(wasixcc --version 2>&1 | head -1) in *'clang version'*) ;; *) echo "FAIL --version"; exit 1 ;; esac
# The -lc that libtool names for a shared library puts no second C library, with its own heap, inside it.
printf '#include <stdlib.h>\nvoid release(void *p) { free(p); }\n' > heap.c
env WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=yes wasixcc -shared -fPIC -g heap.c -o heap.so -lc 2> /dev/null
if grep -q dlfree heap.so; then echo "FAIL -shared -lc: the library carries its own malloc"; exit 1; fi
