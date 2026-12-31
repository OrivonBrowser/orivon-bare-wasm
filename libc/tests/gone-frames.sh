#!/bin/bash
# gone-frames.sh: no call in the last place of a function is handed an address of the frame that the call gives up. The wrapper's own commands make no
# such call, at any level; the link refuses an object that has one and names it (scripts/gone-frames); calls that have to be tail calls stay
# ones and pass; and nothing that the sysroots hold compiled has one.
# Needs scripts/env.sh sourced and libc/dev.sh eh pic run; every other sysroot there is is looked at too.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd); fit=$ROOT/scripts/fit-calls; sysroots=${WASIXCC_SYSROOT_PREFIX:-$ROOT/build/sysroots}
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; cd "$work" || exit 1; red=0
pass () { echo "PASS $1"; }; fail () { echo "FAIL $1"; red=1; [ ! -s log ] || head -8 log | cut -c1-200; }
export WASIXCC_WASM_EXCEPTIONS=yes WASIXCC_RUN_WASM_OPT=no
# count <file>: how many tail calls, how many of them wrong.
count () { "$fit" frames "$1" 2>&1 | sed -n '$s/.*: \([0-9]*\) tail calls, \([0-9]*\) with.*/\1 \2/p'; }

cat > one.h <<'END'
#ifdef __cplusplus
extern "C" {
#endif
struct R { int a, b, c, d; }; struct Big { char all[900]; };
void g(struct R); void h(int, struct Big, struct R); void keep(void *);
#ifdef __cplusplus
}
#endif
END
# Wrong in each of its six functions: by name, two of them, through memcpy, through a pointer, after a branch, behind a loop.
cat > wrong.c <<'END'
#include "one.h"
void f1(const struct R *r) { g(*r); }
void f2(int a, const struct Big *b, const struct R *r) { h(a, *b, *r); }
void f3(void (*to)(struct Big), const struct Big *b) { to(*b); }
void f4(void (*to)(struct R), struct R r) { r.a++; to(r); }
void f5(const struct R *r, const struct R *s, int on) { if (on) s = r; else keep(0); g(*s); }
void f6(const struct R *r, int n) { while (n-- > 0) r++; g(*r); }
END
# Right in every one: a frame of its own that is done with, its address nowhere in the last call; the same variable of the code used for both.
cat > right.cpp <<'END'
#include "one.h"
void next(char *, int); typedef void (*To)(char *, int);
void r1(char *p, int n) { { char room[64]; keep(room); n += room[3]; } [[clang::musttail]] return next(p, n); }
void r2(char *p, int n) { { int room[16]; for (int i = 0; i < n; i++) { keep(room); p += room[i & 15]; } } [[clang::musttail]] return next(p, n); }
void r3(char *p, int n) { { char room[n]; keep(room); p += room[n - 1]; } [[clang::musttail]] return next(p + n, -n); }
void r4(char *p, int n) { { alignas(64) char room[100]; keep(room); n += room[0]; } [[clang::musttail]] return next(p - 100, n); }
void r5(char *p, int n) { { char room[64], *end = room; while (*end++ != n); n = end - room; keep(room); } [[clang::musttail]] return next(p, n); }
void r6(char *p, int n) { { R r{n, 1, 2, 3}; g(r); To to = n > 4 ? next : r1; keep(&r); if (r.a > 2) [[clang::musttail]] return to(p, r.b); } [[clang::musttail]] return next(p, n); }
END
cat > main.c <<'END'
#include "one.h"
void g(struct R r) { (void)r; } void h(int a, struct Big b, struct R r) { (void)a; (void)b; (void)r; } void keep(void *p) { (void)p; }
int main(void) { return 0; }
END
# What must stay a tail call.
cat > must.cpp <<'END'
#include <coroutine>
#include "one.h"
long odd(long, int); long even(long sum, int left) { char room[40]; keep(room); if (left == 0) return sum; [[clang::musttail]] return odd(sum + left, left - 1); }
long odd(long sum, int left) { if (left == 0) return -sum; [[clang::musttail]] return even(sum + left, left - 1); }
struct Task { struct promise_type { std::coroutine_handle<> next; Task get_return_object() { return {std::coroutine_handle<promise_type>::from_promise(*this)}; } std::suspend_always initial_suspend() noexcept { return {}; }
  struct Final { bool await_ready() noexcept { return false; } std::coroutine_handle<> await_suspend(std::coroutine_handle<promise_type> self) noexcept { return self.promise().next; } void await_resume() noexcept {} };
  Final final_suspend() noexcept { return {}; } void return_void() {} void unhandled_exception() {} };
  std::coroutine_handle<promise_type> handle; bool await_ready() { return false; } std::coroutine_handle<> await_suspend(std::coroutine_handle<> from) { handle.promise().next = from; return handle; } void await_resume() {} };
Task part(R r) { g(r); co_return; }
Task whole(int turns) { for (int i = 0; i < turns; i++) co_await part({i, 1, 2, 3}); }
END
cp wrong.c wrong.cpp
for pic in no yes; do
  export WASIXCC_PIC=$pic
  for level in -O0 -O1 -O2 -O3 -Os -Oz; do
    wasix++ $level -c wrong.cpp -o a.o > log 2>&1 && [ "$(count a.o)" = "0 0" ] && pass "pic $pic $level: C++ makes none" || fail "pic $pic $level: C++ makes none ($(count a.o))"
    wasixcc $level -mtail-call -c wrong.c -o a.o > log 2>&1 && [ "$(count a.o)" = "0 0" ] && pass "pic $pic $level: C with -mtail-call makes none" || fail "pic $pic $level: C with -mtail-call makes none ($(count a.o))"
  done
  for level in -O1 -O2 -O3 -Os; do
    wasix++ -std=c++20 $level -c must.cpp -o a.o > log 2>&1; read -r all bad < <(count a.o); [ "${all:-0}" -ge 5 ] && [ "$bad" = 0 ] && pass "pic $pic $level: $all calls that have to be tail calls, none wrong" || fail "pic $pic $level: calls that have to be tail calls (${all:-} ${bad:-})"
    wasix++ $level -foptimize-sibling-calls -c right.cpp -o a.o > log 2>&1; read -r all bad < <(count a.o); [ "${all:-0}" -ge 5 ] && [ "$bad" = 0 ] && pass "pic $pic $level: $all right ones asked for, none refused" || fail "pic $pic $level: right ones asked for (${all:-} ${bad:-})"
    wasix++ $level -foptimize-sibling-calls -c wrong.cpp -o a.o > log 2>&1; "$fit" frames a.o > log 2>&1; n=$(grep -oE '_Z2f[1-6]' log | sort -u | wc -l); [ "$n" = 6 ] && pass "pic $pic $level: all six wrong ones found" || fail "pic $pic $level: the six wrong ones found ($n)"
  done
  # The link, of an object, a library, a file of -flto and a shared library.
  wasixcc -O2 -c main.c -o main.o; wasix++ -O2 -foptimize-sibling-calls -c wrong.cpp -o wrong.o; rm -f libwrong.a out.wasm; llvm-ar cqs libwrong.a wrong.o
  refused () { [ "$2" != 0 ] && [ ! -e out.wasm ] && grep -q 'error: .*out.wasm hands on structures that are gone' log && grep -q '>>> _Z2f[1-6]' log && { [ -z "$3" ] || grep -qF ">>> made so in $3, which" log; } && pass "$1" || fail "$1"; }
  wasix++ main.o wrong.o -o out.wasm > log 2>&1; refused "pic $pic: a link with such an object" $? wrong.o
  wasix++ main.o -Wl,--whole-archive -L. -lwrong -Wl,--no-whole-archive -o out.wasm > log 2>&1; refused "pic $pic: such a library" $? './libwrong.a(wrong.o)'
  wasix++ -O2 -flto -foptimize-sibling-calls -x c++ main.c wrong.cpp -o out.wasm > log 2>&1; refused "pic $pic: made at the link by -flto" $? ''
  wasix++ -s main.o wrong.o -o out.wasm > log 2>&1; [ $? != 0 ] && [ ! -e out.wasm ] && grep -qF '>>> made so in wrong.o' log && pass "pic $pic: with no names left in the program" || fail "pic $pic: with no names left in the program"
  ORIVON_GONE_FRAMES=warn wasix++ main.o wrong.o -o out.wasm > log 2>&1 && [ -s out.wasm ] && grep -q 'warning: .*made\|warning: .*hands on' log && pass "pic $pic: only told of, where that is asked for" || fail "pic $pic: only told of, where that is asked for"
  rm -f out.wasm; wasix++ -O2 -flto -std=c++20 -x c++ main.c wrong.cpp must.cpp -o out.wasm > log 2>&1 && pass "pic $pic: -flto as it is" || fail "pic $pic: -flto as it is"
  rm -f out.wasm
done
wasix++ -shared wrong.o -o out.wasm > log 2>&1; refused "a shared library" $? wrong.o
for lib in "$sysroots"/*/lib/wasm32-wasi; do
  find "$lib" \( -name '*.a' -o -name '*.o' \) -print0 | xargs -0 "$fit" frames > log 2>&1 && ! grep -q 'not read' log && pass "$(basename "${lib%/lib/wasm32-wasi}"): $(wc -l < log) files, $(sed 's/.*: \([0-9]*\) tail calls.*/\1/' log | paste -sd+ | bc) tail calls, none wrong" || fail "$(basename "${lib%/lib/wasm32-wasi}")"
done
exit $red
