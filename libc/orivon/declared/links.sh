#!/bin/bash
# links.sh [eh | fork | pic | forkpic]...: a call to a function declared otherwise than it is defined, in links of every shape: from archives in any
# order, a relocatable link, a stripped one, C++, --wrap, and what has to stay an error. Each prints PASS or FAIL. Needs scripts/env.sh sourced and SHIM.
set -u
ROOT=$(cd "$(dirname "$0")/../../.." && pwd); : "${SHIM:?SHIM names a checkout of orivon-shim}"
d=$(mktemp -d) && chmod 755 "$d" || exit 1; trap 'rm -rf "$d"' EXIT; cd "$d" || exit 1; bad=0
export WASIXCC_SYSROOT_PREFIX=$ROOT/build/sysroots
cat > leaf.c <<'C'
#include <stdarg.h>
#include <stdio.h>
int leaf (int a, int b) { printf("leaf %d %d\n", a, b); return a + b; }
int say (const char *format, ...) { va_list list; va_start(list, format); int n = vprintf(format, list); va_end(list); return n; }
C
echo 'extern void leaf (int); extern int say (); int middle (int a) { leaf(a); say("%s %d\n", "said", a); return a; }' > middle.c
echo 'int middle (int); int main (void) { return middle(1) != 1; }' > main.c
echo 'typedef int vector __attribute__((vector_size(16))); int wide (vector a) { return a[0]; }' > wide.c
echo 'extern int wide (int); int main (void) { return wide(1); }' > calls-wide.c
echo '#include <cstdio>
extern "C" int leaf (int); extern "C" void say (const char *, ...); template <class T> int twice (T a) { return leaf(a) + leaf(a); } inline int once (int a) { return twice(a); }
int main () { try { once(4); throw 1; } catch (int n) { say("caught %d\n", n); } }' > main.cpp
echo 'extern int leaf (); int __real_leaf (int); int __wrap_leaf (int a) { return __real_leaf(a + 100); } int main (void) { leaf(1, 2, 3); return 0; }' > wrap.c
echo 'int printf (const char *, ...);
char *getline (char *line, int n) { printf("own getline %d\n", n); return line; }
int main (void) { char line[4]; getline(line, 3); return 0; }' > own.c
echo '__attribute__((weak)) int absent (int, int); extern int leaf (); int main (void) { int (*volatile f)(int, int) = absent; if (f) f(1, 2); else leaf(7, 8LL); return 0; }' > weak.c
echo '__attribute__((weak)) int absent (int); int call_absent (void) { return absent ? absent(1) : -1; }' > weak2.c
said='leaf 1 0
said 1' caught='leaf 4 0
leaf 4 0
caught 1'
check () { # check <what> <expected output> <program>
  local got; touch checked; got=$(timeout -k 5 60 node "$SHIM/scripts/wasix-run.mjs" "$3" 2>&1 < /dev/null) && [ "$got" = "$2" ] && { echo "PASS $kind: $1"; rm -f checked; return; }
  echo "FAIL $kind: $1"; echo "$got" | head -5 | cut -c1-200; bad=1; return 1
}
# A check that ran has said what it found, and took the program away.
unbuilt () { [ -f checked ] && { rm -f checked; return; }; echo "FAIL $kind: $1 does not build"; grep -v '^Error: Command' log | head -5 | cut -c1-200; bad=1; }
for kind in "${@:-eh}"; do
  case $kind in eh) export WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=no ;; pic) export WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_PIC=yes ;; fork) export WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=no ;; forkpic) export WASIXCC_WASM_EXCEPTIONS=no WASIXCC_PIC=yes ;; esac
  rm -f ./*.o ./*.a
  for lto in "" -flto; do
    for f in leaf middle main wide calls-wide wrap own weak weak2; do wasixcc $lto -O1 -w -c $f.c -o $f.o || exit 1; done
    rm -f ./*.a; llvm-ar rcs libleaf.a leaf.o; llvm-ar rcs libmiddle.a middle.o
    mkdir -p other; cp middle.o other/leaf.o; llvm-ar rcs libboth.a leaf.o; llvm-ar qcs libboth.a other/leaf.o; llvm-ar rcsT libthin.a middle.o leaf.o
    { wasixcc $lto main.o middle.o leaf.o -o p.wasm; } > log 2>&1 && check "objects $lto" "$said" p.wasm || unbuilt "objects $lto"
    { wasixcc $lto main.o -L. -lleaf -lmiddle -o p.wasm; } > log 2>&1 && check "a library that calls an earlier one $lto" "$said" p.wasm || unbuilt "a library that calls an earlier one $lto"
    { wasixcc $lto main.o -L. -lmiddle -lleaf -o p.wasm; } > log 2>&1 && check "a library that calls a later one $lto" "$said" p.wasm || unbuilt "a library that calls a later one $lto"
    { wasixcc $lto main.o ./libboth.a -o p.wasm; } > log 2>&1 && check "two members of one name $lto" "$said" p.wasm || unbuilt "two members of one name $lto"
    { wasixcc $lto main.o -Wl,--start-group -l:libthin.a -Wl,--end-group -L. -o p.wasm; } > log 2>&1 && check "a thin archive $lto" "$said" p.wasm || unbuilt "a thin archive $lto"
    { wasixcc $lto main.o -L. -Wl,--whole-archive -lmiddle -lleaf -Wl,--no-whole-archive -o p.wasm; } > log 2>&1 && check "libraries taken whole $lto" "$said" p.wasm || unbuilt "libraries taken whole $lto"
    { wasixcc $lto main.o middle.o leaf.o -Wl,--fatal-warnings -Wl,--strip-all -o p.wasm; } > log 2>&1 && check "stripped, with fatal warnings $lto" "$said" p.wasm || unbuilt "stripped, with fatal warnings $lto"
    { wasixcc $lto wrap.o leaf.o -Wl,--wrap=leaf -o p.wasm; } > log 2>&1 && check "--wrap $lto" 'leaf 101 0' p.wasm || unbuilt "--wrap $lto"
    { wasixcc $lto own.o -o p.wasm; } > log 2>&1 && check "a function of the program under a name of the library $lto" 'own getline 3' p.wasm || unbuilt "a function of the program under a name of the library $lto"
    { wasixcc $lto weak.o weak2.o leaf.o -o p.wasm; } > log 2>&1 && check "a weak function nobody defines $lto" 'leaf 7 8' p.wasm || unbuilt "a weak function nobody defines $lto"
    if wasixcc $lto calls-wide.o wide.o -o bad.wasm > log 2>&1 || [ -f bad.wasm ] || ! grep -q 'no conversion' log || ! grep -q "calls-wide.o\|what -flto made" log; then echo "FAIL $kind: a vector for a number $lto"; head -5 log; bad=1; else echo "PASS $kind: a vector for a number is refused, with the files named $lto"; fi
  done
  for f in leaf middle main; do wasixcc -O1 -w -g -c $f.c -o $f.o || exit 1; done
  echo 'int shared[4]; int g; int far (void); int main (void) { return far() + g; }' > common1.c; echo 'int shared[400], g; int far (void) { shared[399] = 1; return shared[0]; }' > common2.c
  echo 'int printf (const char *, ...); extern int shared[]; int after[90]; int g = 0; __attribute__((constructor)) static void see (void) { printf("%d\n", (char *)after - (char *)shared >= 1600 || (char *)shared - (char *)after >= 360); }' > common3.c
  for lto in "" -flto; do { wasixcc $lto -w -O1 -fcommon common1.c common2.c common3.c -o p.wasm; } > log 2>&1 && check "-fcommon: one variable of many files, the largest $lto" 1 p.wasm || unbuilt "-fcommon $lto"; done
  { wasixcc main.o middle.o leaf.o -Wl,-z,relro,-z,now -Wl,-z,noexecstack -Wl,--push-state,--as-needed -lm -Wl,--pop-state -Wl,--eh-frame-hdr -Wl,--fatal-warnings -o p.wasm; } > log 2>&1 && check "what a hardened makefile tells the linker" "$said" p.wasm || unbuilt "what a hardened makefile tells the linker"
  { wasixcc middle.o leaf.o -nostdlib -Wl,-r -o joined.o && wasixcc main.o joined.o -o p.wasm; } > log 2>&1 && check "a relocatable link" "$said" p.wasm || unbuilt "a relocatable link"
  { wasixcc middle.o main.o -nostdlib -Wl,-r -o joined.o && wasixcc joined.o leaf.o -o p.wasm; } > log 2>&1 && check "a relocatable link that leaves the function out" "$said" p.wasm || unbuilt "a relocatable link that leaves the function out"
  echo 'int main (void) { int middle (int); say("prototyped\n"); return middle(1) != 1; }' > main3.c; echo 'int say (const char *, ...); void other (void) { say("%d\n", 1); }' > other.c
  { wasixcc -w -c other.c -o other.o && wasixcc -w -g main.c middle.c leaf.c -o p.wasm; } > log 2>&1 && check "compiled and linked at once" "$said" p.wasm || unbuilt "compiled and linked at once"
  # A build with fork throws only with a sysroot of its own (libc/dev.sh forkeh).
  case $kind in fork*) continue ;; esac
  { wasix++ -w -O1 main.cpp leaf.o -o p.wasm; } > log 2>&1 && check "C++" "$caught" p.wasm || unbuilt "C++"
done
exit $bad
