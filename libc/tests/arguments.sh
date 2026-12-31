#!/bin/bash
# arguments.sh: the word that an option takes is no file of the command, whatever it ends in, and a file is what -x says it is. The compiler makes the
# same object with such an option as without it, and the linker the same program. Also what the wrappers do where no -o names the output.
# Needs scripts/env.sh sourced and libc/dev.sh eh run.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd); sysroots=${WASIXCC_SYSROOT_PREFIX:-$ROOT/build/sysroots}
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; cd "$work" || exit 1; red=0
pass () { echo "PASS $1"; }; fail () { echo "FAIL $1"; red=1; [ ! -s log ] || head -8 log | cut -c1-200; }
same () { if [ -s "$2" ] && cmp -s "$2" "$3"; then pass "$1"; else fail "$1"; fi; }
export WASIXCC_RUN_WASM_OPT=no WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no

# Each has to be compiled a second time: a word before a pointer, a setjmp beside C++ scopes.
echo 'unsigned before(unsigned *p) { return p[-sizeof (int) / 4u]; }' > word.c
printf '#include <csetjmp>\nstruct Scope { Scope(); ~Scope(); };\nint g(int);\nint jumps() { std::jmp_buf b; if (setjmp(b)) return 1; { Scope s; g(1); } return 0; }\n' > jump.cpp
: > empty.h; cp word.c image.h; mkdir own.h; cp jump.cpp jump.h
wasixcc -O1 -w -c word.c -o word.o 2> log || fail "word.c"
wasix++ -O1 -c jump.cpp -o jump.o 2> log || fail "jump.cpp"
for option in -DCONF=conf.h "-D CONF=conf.h" -DCONF=conf.hpp -includeempty.h "-include empty.h" -iquoteown.h "-iquote own.h" "-I own.h" "-MD -MF said.h" "-MD -MT word.h" "-MJ said.h"; do
  rm -f with.o
  # shellcheck disable=SC2086
  wasixcc -O1 -w $option -c word.c -o with.o 2> log; same "word.c with $option" with.o word.o
  rm -f with.o
  # shellcheck disable=SC2086
  wasix++ -O1 $option -c jump.cpp -o with.o 2> log; same "jump.cpp with $option" with.o jump.o
done
# The object names no file, so one of the same text is the same object.
wasixcc -O1 -w -x c -c image.h -o with.o 2> log; same "a program's text in a header, -x c" with.o word.o
wasixcc -O1 -w -xc -c image.h -o with.o 2> log; same "a program's text in a header, -xc" with.o word.o
wasix++ -O1 -x c++ -c jump.h -o with.o 2> log; same "a program's text in a header, -x c++" with.o jump.o
rm -f empty.h.pch; if wasixcc -x none empty.h 2> log && [ -s empty.h.pch ]; then pass "a header after -x none"; else fail "a header after -x none"; fi
rm -f empty.h.pch

# What a call without a parameter list was is told of the first compile, and the second does not write over it.
printf 'int foo();\nint f(unsigned *p) { return foo(1) + p[-sizeof (int) / 4u]; }\n' > calls.c
wasixcc -O1 -w -c calls.c -o quiet.o 2> log; wasixcc -O1 -c calls.c -o said.o 2> log
if grep -qa orivon.unprototyped said.o && cmp -s said.o quiet.o; then pass "a call of what has no parameter list, in a file compiled twice"; else fail "a call of what has no parameter list, in a file compiled twice"; fi

# With no -o each file has the object of its name.
mkdir a && cd a && { wasixcc -O1 -w -c ../word.c 2> ../log; wasix++ -O1 -c ../jump.cpp 2>> ../log; cd ..; }
same "word.c without -o" a/word.o word.o; same "jump.cpp without -o" a/jump.o jump.o
mkdir b && cd b && { wasix++ -O1 -w -c ../jump.cpp ../word.c 2> ../log; cd ..; }
wasix++ -O1 -w -c word.c -o word2.o 2> log
same "two files without -o, the first" b/jump.o jump.o; same "two files without -o, the second" b/word.o word2.o

# The linker: a map, a name and a search word that end as a library or an object does.
printf '#include <dlfcn.h>\n#include <stdlib.h>\n#include <stdio.h>\nint main(int n, char **v) { char *p = strdup(v[0]); puts(p); qsort(p, 1, 1, 0); printf("%%d", !dlsym(RTLD_DEFAULT, v[1])); }\n' | sed '1i #include <string.h>' > main.c
echo 'int in_library(void) { return 3; }' > library.c; wasixcc -c library.c -o library.o 2> log && wasixar rcs libown.a library.o
wasixcc -O1 -c main.c -o main.o 2> log
wasixcc -rdynamic main.o -L. -lown -o plain.wasm 2> log || fail "a program that calls dlsym"
for option in -Wl,-Map=said.a -Wl,-Map,said.a -Wl,--Map,said.o "-Xlinker -Map -Xlinker said.a" -Wl,--trace-symbol,x.a; do
  : > said.o; rm -f with.wasm said.a
  # shellcheck disable=SC2086
  wasixcc -rdynamic $option main.o -L. -lown -o with.wasm > log 2>&1; same "a link with $option" with.wasm plain.wasm
done
wasixcc -rdynamic -Wl,-Map=said.map main.o -o with.wasm 2> log
if grep -q 'main.o' said.map && grep -q '<qsort>\|qsort' said.map; then pass "the map that was asked for"; else fail "the map that was asked for"; fi
wasixcc -rdynamic main.o -L . -l own -o with.wasm 2> log; same "-L and -l in two words" with.wasm plain.wasm
exit $red
