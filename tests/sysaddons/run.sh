#!/bin/bash
# run.sh [package]...: each package's own test.js in bare.wasm, at /app of the program's disk (at `/`, the runtime's bundle would read the test's
# node_modules as its own). Needs dist/bare.wasm, src/, scripts/env.sh's
# node and SHIM. IN=native BARE_NATIVE=<a native bare> runs the same folders on this machine instead. PASS only when every file ends with status 0 and a tally
# with nothing failed and nothing skipped. Options that the package's own `test` script gives to `bare` are given here too. SUITES names where suites.mjs put them (made there when absent); PROGRAM another program.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd); SUITES=${SUITES:-$ROOT/build/sysaddons/suites}; OUT=${OUT:-$ROOT/build/sysaddons/run}
PROGRAM=${PROGRAM:-$ROOT/dist/bare.wasm}; . "$ROOT/tests/program.sh"; runs_in "$PROGRAM"
all="bare-fs bare-os bare-posix bare-tty bare-signals bare-subprocess bare-thread bare-channel bare-broadcast-channel bare-inspector bare-repl fs-native-extensions"
[ -d "$SUITES" ] || node "$ROOT/tests/sysaddons/suites.mjs" "$SUITES" > /dev/null || { echo "no suites"; echo FAIL; exit 1; }
mkdir -p "$OUT"
one () {
  local name=$1 d=$OUT/$1 log=$OUT/$1.log rc options
  rm -rf "${d:?}" "$OUT/$name.skips"; mkdir -p "$d"; cp -a "$SUITES/$name" "$d/app"
  options=$(node -p "/^bare((?: --[a-z-]+)+) test\.js$/.exec(require('$d/app/package.json').scripts?.test)?.[1] ?? ''")
  if [ -n "${BARE_NATIVE:-}" ]; then
    (cd "$d/app" && timeout 300 "$BARE_NATIVE" $options test.js > "$log" 2>&1 < /dev/null); rc=$?
  else
    node "$ROOT/tests/sysaddons/skips.mjs" "$d/app" "$name" > "$OUT/$name.skips"
    # The host answers os.execPath() with /program.wasm: the program lies there, so that a test can start it again.
    cp "$PROGRAM" "$d/program.wasm"
    # A pipe nothing writes: the runner fails at its end when stdin is /dev/null.
    [ -p "$OUT/stdin" ] || mkfifo "$OUT/stdin"
    timeout 300 "$ROOT/scripts/run.sh" --dir "$d" --cwd /app --argv0 /program.wasm "$d/program.wasm" $options /app/test.js <> "$OUT/stdin" > "$log" 2>&1; rc=$?
  fi
  echo "$name: status $rc $(grep -E '^# (tests|asserts) =' "$log" | tr '\n' ' ')notok=$(grep -cE '^ *not ok [0-9]+ - ' "$log") skipped=$(grep -c '^skipped' "$OUT/$name.skips" 2>/dev/null || echo 0)"
}
for name in ${*:-$all}; do
  one "$name" > "$OUT/$name.line" &
  while [ "$(jobs -r | wc -l)" -ge 4 ]; do wait -n; done
done
wait
bad=0
for name in ${*:-$all}; do cat "$OUT/$name.line"; grep -q ': status 0 # tests = .*notok=0 skipped=0$' "$OUT/$name.line" || bad=1;
  cat "$OUT/$name.skips" 2>/dev/null | sed 's/^/  /'; done
[ $bad = 0 ] && echo "PASS in $RAN" || { echo "FAIL in $RAN"; exit 1; }
