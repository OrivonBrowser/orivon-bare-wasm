#!/bin/bash
# run.sh [names]: compiles and runs the C tests on the host, about a minute. Needs scripts/env.sh sourced, SHIM a checkout of
# orivon-shim whose host answers orivon_32v1.syscall. udx fetches libudx and libuv and needs cmake and ninja: without one of them it says SKIP.
set -u
here=$(cd "$(dirname "$0")" && pwd); root=$(cd "$here/../.." && pwd); out=$root/build/tests
: "${SHIM:?SHIM names a checkout of orivon-shim}"
mkdir -p "$out"
names=${*:-abort alarm cwd setsid sigsuspend stat sockopt linux-calls identity interfaces sched memory processes users statvfs sysconf udx cxx userlib mainlib driver levels valid gone-frames header-first arguments kit kit-source}
failed=0
for name in $names; do
  if [ "$name" = udx ]; then
    if ! command -v cmake > /dev/null || ! command -v ninja > /dev/null; then echo "SKIP udx: this computer has no cmake or no ninja"; continue; fi
    if ! node "$root/scripts/fetch.mjs" libudx libuv > "$out/udx-fetch.log" 2>&1; then echo "SKIP udx: its sources cannot be fetched: $(grep -m1 -iE 'error|curl|fatal' "$out/udx-fetch.log" | cut -c1-160)"; continue; fi
  fi
  work=$(mktemp -d "$out/$name.XXXXXX")
  # With exceptions on, unistd.h declares no fork, so setsid.c leaves its forked child out.
  defines=; [ "$name" = setsid ] && defines=-DNO_FORK
  if [ "$name" = abort ]; then
    if SHIM=$SHIM bash "$here/abort.sh" "$work" > "$work/run.log" 2>&1; then echo "PASS $name"; rm -rf "$work"
    else echo "FAIL $name"; grep -E 'FAIL|error' "$work/run.log" | head -8 | cut -c1-200; failed=1; fi
    continue
  fi
  if [ "$name" = userlib ]; then
    if SHIM=$SHIM bash "$here/userlib.sh" "$work" > "$work/run.log" 2>&1; then echo "PASS $name"; rm -rf "$work"
    else echo "FAIL $name"; grep -E 'FAIL|error|exception' "$work/run.log" | head -8 | cut -c1-200; failed=1; fi
    continue
  fi
  if [ "$name" = mainlib ] || [ "$name" = driver ]; then
    if SHIM=$SHIM bash "$here/$name.sh" "$work" > "$work/run.log" 2>&1; then echo "PASS $name"; rm -rf "$work"
    else echo "FAIL $name"; grep -E "FAIL|error" "$work/run.log" | head -8 | cut -c1-200; failed=1; fi
    continue
  fi
  if [ "$name" = kit ]; then
    if SHIM=$SHIM bash "$here/kit.sh" "$work" > "$work/run.log" 2>&1; then echo "PASS $name"; rm -rf "$work"
    else echo "FAIL $name"; grep -E 'FAIL' "$work/run.log" | head -8 | cut -c1-200; failed=1; fi
    continue
  fi
  if [ "$name" = levels ] || [ "$name" = valid ] || [ "$name" = gone-frames ] || [ "$name" = header-first ] || [ "$name" = arguments ] || [ "$name" = kit-source ]; then
    if bash "$here/$name.sh" "$work" > "$work/run.log" 2>&1; then echo "PASS $name"; rm -rf "$work"
    else echo "FAIL $name"; grep -v "^PASS" "$work/run.log" | head -8 | cut -c1-200; failed=1; fi
    continue
  fi
  if [ "$name" = cxx ]; then wasix++ -std=c++20 -O1 "$here/cxx.cpp" -o "$work/cxx.wasm" > "$work/build.log" 2>&1
  elif [ "$name" = udx ]; then bash "$here/udx.sh" "$work" > "$work/build.log" 2>&1; else wasixcc -O1 $defines "$here/$name.c" -o "$work/$name.wasm" > "$work/build.log" 2>&1; fi
  if [ $? != 0 ]; then echo "FAIL $name: does not build"; grep -m5 error "$work/build.log" | cut -c1-200; failed=1; continue; fi
  (cd "$work" && SHIM=$SHIM timeout 30 bash "$root/scripts/run.sh" "$name.wasm" > run.log 2>&1); status=$?
  if [ $status = 0 ]; then echo "PASS $name"; rm -rf "$work"
  else echo "FAIL $name: status $status"; grep -E 'FAIL|Error|Assert' "$work/run.log" | head -8 | cut -c1-200; failed=1; fi
done
[ $failed = 0 ] && echo "RESULT PASS" || echo "RESULT FAIL"
exit $failed
