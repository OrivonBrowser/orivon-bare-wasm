#!/bin/bash
# header-first.sh: precompiled headers. A header by itself becomes one, by each way build systems ask for it, and a file that has it before its own
# text is the program it is without it: also one that the compiler has to compile a second time (scripts/clang): a word before a pointer, a setjmp
# beside C++ scopes. One made with other flags is refused by the compiler's own words.
# Needs scripts/env.sh sourced and the sysroots of libc/dev.sh: eh, and fork and pic where they are.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd); sysroots=${WASIXCC_SYSROOT_PREFIX:-$ROOT/build/sysroots}
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; cd "$work" || exit 1; red=0
pass () { echo "PASS $1"; }; fail () { echo "FAIL $1"; red=1; [ ! -s log ] || head -8 log | cut -c1-200; }
export WASIXCC_RUN_WASM_OPT=no

printf '#include <stdlib.h>\n#include <setjmp.h>\n#define SAID 7\n' > h.h
printf '#include <vector>\n#include <string>\n#include <csetjmp>\nstruct Scope { Scope(); ~Scope(); };\n' > h.hpp
echo 'unsigned before(unsigned *p) { return p[-sizeof (int) / 4u] + SAID; }' > word.c
echo 'int g(int); int jumps(void) { jmp_buf b; if (setjmp(b)) return SAID; return g(1); }' > jump.c
echo 'unsigned before(unsigned *p, std::vector<int> &v) { return p[-sizeof (int) / 4u] + v.size(); }' > word.cpp
echo 'int g(int); int jumps() { std::jmp_buf b; std::vector<int> v(3); if (setjmp(b)) return v[0]; { Scope s; g(1); } return 0; }' > jump.cpp

# same <what> <with> <without>: the two objects are the same.
same () { if [ -s "$2" ] && cmp -s "$2" "$3"; then pass "$1"; else fail "$1"; fi; }
for kind in eh fork pic; do
  root=sysroot-exnref-eh pic=no throws=yes
  case $kind in fork) root=sysroot throws=no ;; pic) root=sysroot-exnref-ehpic pic=yes ;; esac
  [ -d "$sysroots/$root/lib" ] || { echo "SKIP $kind: no $root"; continue; }
  export WASIXCC_PIC=$pic WASIXCC_WASM_EXCEPTIONS=$throws
  rm -f ./*.pch ./*.o
  # As Meson, a makefile, somebody by hand, and CMake write it.
  : > log
  wasixcc -O1 -x c-header h.h -o meson.pch >> log 2>&1 && wasixcc -O1 -x c-header -c h.h -o make.pch >> log 2>&1 && wasixcc -O1 h.h >> log 2>&1 &&
    wasixcc -O1 -Xclang -emit-pch -x c-header -o cmake.pch -c h.h >> log 2>&1
  if [ -s meson.pch ] && [ -s make.pch ] && [ -s h.h.pch ] && [ -s cmake.pch ]; then pass "$kind: a C header is made ready"; else fail "$kind: a C header is made ready"; fi
  : > log
  wasix++ -O1 -x c++-header h.hpp -o meson.hpp.pch >> log 2>&1 && wasix++ -O1 h.hpp >> log 2>&1 && wasix++ -O1 -Xclang -emit-pch -x c++-header -o cmake.hpp.pch -c h.hpp >> log 2>&1
  if [ -s meson.hpp.pch ] && [ -s h.hpp.pch ] && [ -s cmake.hpp.pch ]; then pass "$kind: a C++ header is made ready"; else fail "$kind: a C++ header is made ready"; fi
  mv h.h.pch kept.pch; mv h.hpp.pch kept.hpp.pch
  for what in word jump; do
    wasixcc -O1 -w -include h.h -c $what.c -o without.o > log 2>&1
    wasixcc -O1 -w -include-pch meson.pch -c $what.c -o with.o > log 2>&1; same "$kind: $what.c, -include-pch" with.o without.o
    wasixcc -O1 -w -Winvalid-pch -Xclang -include-pch -Xclang cmake.pch -Xclang -include -Xclang h.h -c $what.c -o cmake.o > log 2>&1; same "$kind: $what.c, as CMake" cmake.o without.o
    wasix++ -O1 -w -include h.hpp -c $what.cpp -o without.o > log 2>&1
    wasix++ -O1 -w -include-pch meson.hpp.pch -c $what.cpp -o with.o > log 2>&1; same "$kind: $what.cpp, -include-pch" with.o without.o
    # Beside its header by the compiler's own name, it is found.
    cp kept.hpp.pch h.hpp.pch; wasix++ -O1 -w -include h.hpp -c $what.cpp -o beside.o > log 2>&1; same "$kind: $what.cpp, -include" beside.o without.o; rm -f h.hpp.pch
  done
  # Where no -o names the object: the same one, of one file and of two.
  wasix++ -O1 -w -include h.hpp -c word.cpp -o without.o > log 2>&1; wasix++ -O1 -w -include h.hpp -c jump.cpp -o without2.o > log 2>&1
  cp kept.hpp.pch h.hpp.pch; mkdir -p bare
  (cd bare && rm -f ./*.o && wasix++ -O1 -w -include ../h.hpp -c ../word.cpp) > log 2>&1; same "$kind: word.cpp, no -o" bare/word.o without.o
  (cd bare && rm -f ./*.o && wasix++ -O1 -w -include ../h.hpp -c ../word.cpp ../jump.cpp) > log 2>&1
  same "$kind: two files, no -o, the first" bare/word.o without.o; same "$kind: two files, no -o, the second" bare/jump.o without2.o
  # A header that was edited since, or made with other flags, is refused there too and leaves nothing of itself behind.
  refused () { if [ $1 != 0 ] && [ -z "$(ls bare)" ] && grep -q "$3" log; then pass "$kind: $2"; else fail "$kind: $2"; fi; }
  for files in ../word.cpp "../word.cpp ../jump.cpp"; do
    rm -f bare/*; (cd bare && wasix++ -O1 -w -fno-rtti -include ../h.hpp -c $files) > log 2>&1; refused $? "other flags are refused, no -o, $files" 'in precompiled file'
    rm -f bare/*; (cd bare && wasix++ -O1 -w -std=c++20 -include ../h.hpp -c $files) > log 2>&1; refused $? "another standard is refused, no -o, $files" 'in precompiled file\|precompiled file was'
  done
  cp h.hpp kept.hpp; echo '#define NEW 1' >> h.hpp
  for files in ../word.cpp "../word.cpp ../jump.cpp"; do
    rm -f bare/*; (cd bare && wasix++ -O1 -w -include ../h.hpp -c $files) > log 2>&1; refused $? "an edited header is refused, no -o, $files" 'has been modified since'
  done
  cp kept.hpp h.hpp; rm -f h.hpp.pch
  rm -f other.o
  if ! wasix++ -O1 -fno-rtti -include-pch meson.hpp.pch -c word.cpp -o other.o > log 2>&1 && grep -q 'type information was enabled in precompiled file' log; then pass "$kind: other flags are refused by name"; else fail "$kind: other flags are refused by name"; fi
  if [ $kind != fork ]; then
    wasixcc -O1 -flto -x c-header h.h -o lto.pch > log 2>&1 && wasixcc -O1 -w -flto -include-pch lto.pch -c word.c -o lto.o >> log 2>&1
    if [ -s lto.o ] && ! grep -q error log; then pass "$kind: with -flto"; else fail "$kind: with -flto"; fi
  fi
done
# A header among sources, or one only looked at, is what it was.
export WASIXCC_PIC=no WASIXCC_WASM_EXCEPTIONS=yes; rm -f ./*.pch
if wasixcc -E h.h > said 2> log && grep -q jmp_buf said && wasixcc -fsyntax-only h.h 2> log && [ -z "$(ls ./*.pch 2> /dev/null)" ]; then pass "a header that is only read"; else fail "a header that is only read"; fi
exit $red
