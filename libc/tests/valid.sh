#!/bin/bash
# valid.sh: a program or shared library that no engine would compile is an error of the link (scripts/fit-calls check), which names the function
# and the object it was wrong in already; and C++ with a stack protector is valid in every build that has tail calls, at every level, with -flto too.
# The wrapper asks for no tail call that need not be one, and the fault is in those: they are asked for here (-foptimize-sibling-calls).
# Needs scripts/env.sh sourced and libc/dev.sh eh pic run.
set -u
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; cd "$work" || exit 1; red=0
pass () { echo "PASS $1"; }; fail () { echo "FAIL $1"; red=1; }
export WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_RUN_WASM_OPT=no
cat > ends.cpp <<'END'
extern "C" int memcmp(const void *, const void *, unsigned long); extern "C" void *memcpy(void *, const void *, unsigned long);
extern "C" unsigned long strlen(const char *);
void last(void *, int, bool); bool ask(const char *);
void ends(void *to, const char *name) {
  bool on = ask(name);
  { char room[64]; memcpy(room, name, strlen(name)); on = on && memcmp(room, "qt.", 3) == 0; }
  last(to, 2, on);
}
END
cat > main.cpp <<'END'
__attribute__((noinline)) void last(void *to, int, bool on) { *(int *)to = on; } __attribute__((noinline)) bool ask(const char *) { return true; }
void ends(void *, const char *);
int main() { int said = 0; ends(&said, "qt.x"); return !said; }
END
for pic in no yes; do
  export WASIXCC_PIC=$pic
  for flags in -O1 -O2 -O3 -Os "-O2 -flto"; do for guard in -fstack-protector -fstack-protector-strong -fstack-protector-all; do
    # shellcheck disable=SC2086
    if wasix++ $flags -foptimize-sibling-calls $guard ends.cpp main.cpp -o good.wasm > log 2>&1; then pass "pic $pic $flags $guard"; else fail "pic $pic $flags $guard"; head -5 log; fi
  done; done
  # The compiler as it is without the mend: the object is wrong, and the link says so.
  wasix++ -O2 -fstack-protector-strong -foptimize-sibling-calls -mllvm -enable-selectiondag-sp=true -c ends.cpp -o wrong.o || fail "pic $pic: the wrong object is made"
  wasix++ -O2 -c main.cpp -o main.o; rm -f wrong.wasm
  if wasix++ main.o wrong.o -o wrong.wasm > log 2>&1; then fail "pic $pic: a wrong program is linked"; else pass "pic $pic: a wrong program is no program"; fi
  grep -q 'not valid WebAssembly: .*_Z4endsPvPKc' log && grep -q '>>> already so in wrong.o' log && [ ! -e wrong.wasm ] && pass "pic $pic: the function and the file are named" || { fail "pic $pic: the function and the file are named"; cat log; }
  rm -f libwrong.a; llvm-ar cqs libwrong.a wrong.o; wasix++ main.o -L. -lwrong -o wrong.wasm > log 2>&1; grep -q '>>> already so in ./libwrong.a(wrong.o)' log && pass "pic $pic: in a library" || { fail "pic $pic: in a library"; cat log; }
done
wasix++ -shared wrong.o -o libwrong.so > log 2>&1; grep -q 'not valid WebAssembly' log && [ ! -e libwrong.so ] && pass "a shared library" || { fail "a shared library"; cat log; }
exit $red
