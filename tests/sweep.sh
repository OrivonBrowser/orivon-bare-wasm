#!/bin/bash
# sweep.sh [name]...: the own test suite of every add-on linked into the program (bare/addons.json), and of Bare itself (name `bare`), in bare.wasm, and with
# IN=native BARE_NATIVE=<a native bare> in the native one. It only picks a runner for each name: m3-addons.sh, netaddons/suites.sh or sysaddons/run.sh
# (the others are prepared from src/ and given to the last). One line a suite: name version ran passed failed, then how it ended.
# `ran` counts tests (files for `bare`), without the `skipped` ones; a suite that ended without a tally counts the tests it reported and says `cut`. JOBS suites at once (1).
# Needs src/, scripts/env.sh's node and SHIM. PROGRAM another program; OUT where logs and lines go (build/sweep).
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); export PROGRAM=${PROGRAM:-$ROOT/dist/bare.wasm}
side=${IN:-wasix}; OUT=${OUT:-$ROOT/build/sweep}; R=$OUT/$side; mkdir -p "$R"
M3="udx-native sodium-native quickbit-native simdle-native rabin-native rocksdb-native"
NET="bare-zlib bare-crypto bare-dns bare-tcp bare-dgram bare-tls"
SYS="bare-fs bare-os bare-posix bare-tty bare-signals bare-subprocess bare-thread bare-channel bare-broadcast-channel bare-inspector bare-repl fs-native-extensions"
linked=$(node -p "require('$ROOT/bare/addons.json').map((a) => a.addon).join(' ')")
[ $# -gt 0 ] || set -- $linked bare
in_list () { [[ " $2 " == *" $1 "* ]]; }

# The sources' tests with the linked versions of what they require, for the suites no runner prepares itself.
prepare () {
  local name=$1 d=$OUT/suites/$1 v
  [ -e "$d/.ready" ] && return 0
  rm -rf "${d:?}"; mkdir -p "$OUT/suites"; cp -a "$ROOT/src/$name" "$d" || return 1; rm -rf "$d/.git" "$d/node_modules" "$d/package-lock.json"
  node "$ROOT/tests/pin-linked.mjs" "$d" > /dev/null
  (cd "$d" && npm i --no-audit --no-fund --ignore-scripts > npm.log 2>&1) || { echo "$name: npm failed, $d/npm.log"; return 1; }
  node "$ROOT/tests/pin-linked.mjs" --check "$d" || return 1
  v=$(node -p "require('$d/package.json').version")
  # A package with no native part has no prebuilds, which is no fault.
  curl -sSfL "$(npm view "$name@$v" dist.tarball)" | tar xz -C "$d" --strip-components=1 package/prebuilds 2> /dev/null
  # A package that names its test files to the runner, not in a test.js of its own.
  # A package whose `test` script names one file runs that one, not every file beside it (a fuzzer, helpers).
  local named; named=$(node -p "/^(?:brittle-)?(?:bare|node)(?: --?[a-z-]+)* ([^ ]+\\.m?js)$/.exec(require('$d/package.json').scripts?.['test:bare'] ?? require('$d/package.json').scripts?.test ?? '')?.[1] ?? ''")
  if [ ! -e "$d/test.js" ] && [ -n "$named" ] && [ -e "$d/$named" ]; then echo "import('./$named')" > "$d/test.js"; fi
  if [ ! -e "$d/test.js" ] && [ -e "$d/test.mjs" ]; then echo "import('./test.mjs')" > "$d/test.js"; fi
  [ -e "$d/test.js" ] || [ -e "$d/test/all.js" ] || [ $name = bare ] || (cd "$d" && for f in test/*.js; do [ -e "$f" ] && echo "require('./$f')"; done > test.js)
  touch "$d/.ready"
}

# tally <log>...: ran passed failed cut
tally () {
  awk '
    FNR == 1 { if (seen++) close_file(); ok = 0; bad = 0; total = -1 }
    /^ok [0-9]+/ { ok++ } /^not ok [0-9]+/ { bad++ }
    /^# tests = [0-9]+\/[0-9]+/ { split($4, n, "/"); total = n[2]; passed = n[1] }
    function close_file() { if (total >= 0) { T += total; P += passed } else { T += ok + bad; P += ok; cut++ } }
    END { if (seen) close_file(); printf "%d %d %d %d", T, P, T - P, cut + (seen ? 0 : 1) }
  ' "$@" 2> /dev/null
}

runtime () { # Bare's own test files, each a program that ends with 0 when it holds
  local d=$R/bare/app f rc ran=0 passed=0
  rm -rf "${R:?}/bare"; mkdir -p "$R/bare"
  prepare bare > "$R/bare.run" 2>&1 || { echo "bare 0 0 0 0 not prepared" > "$R/bare.line"; return; }
  cp -a "$OUT/suites/bare" "$d"
  # The host answers os.execPath() with /program.wasm: the program lies there, so that a test can start it again.
  [ "$side" = native ] || cp "$PROGRAM" "$R/bare/program.wasm"
  for f in "$d"/test/*.js "$d"/test/*.mjs "$d"/test/*.cjs; do
    f=test/$(basename "$f")
    if [ "$side" = native ]; then (cd "$d" && timeout 30 "$BARE_NATIVE" "$f" > /dev/null 2> "$R/bare/err" < /dev/null); rc=$?
    else timeout 60 "$ROOT/scripts/run.sh" --dir "$R/bare" --cwd /app --argv0 /program.wasm "$R/bare/program.wasm" "/app/$f" > /dev/null 2> "$R/bare/err" < /dev/null; rc=$?; fi
    ran=$((ran + 1)); [ $rc = 0 ] && passed=$((passed + 1))
    echo "$f $rc $(grep -vE '^\s+at ' "$R/bare/err" | grep -m1 -E 'Error|error|abort|Assert' | cut -c1-160)"
  done > "$R/bare/files"
  set -- $(awk '{ n++; if ($2 == 0) p++ } END { print n+0, p+0 }' "$R/bare/files")
  echo "bare $(node -p "require('$ROOT/deps.json').libraries.bare.ref.slice(1)") $1 $2 $(($1 - $2)) files" > "$R/bare.line"
}

one () {
  local name=$1 d=$R/$1 how logs version
  version=$(node -p "require('$ROOT/src/$name/package.json').version")
  rm -rf "${d:?}"; mkdir -p "$d"
  if in_list "$name" "$M3"; then
    OUT=$d PACKAGES=$name timeout 1500 bash "$ROOT/tests/m3-addons.sh" > "$d.run" 2>&1; how="status $?"
    logs=("$d/$name"-*.log); how="$(grep -oE ': status [0-9]+' "$d.run" | awk '{print $3}' | sort -u | tr '\n' ',' | sed 's/,$//;s/^/status /')"
  elif in_list "$name" "$NET"; then
    OUT=$d PACKAGES=$name timeout 900 bash "$ROOT/tests/netaddons/suites.sh" > "$d.run" 2>&1
    logs=("$d"/*/"$name".log); how="$(grep -oE "status [0-9]+" "$d.run" | head -1) left-out=$(grep -c "^$name left out" "$d.run")"
  else
    local suites=$OUT/suites
    if in_list "$name" "$SYS"; then
      suites=$OUT/suites-sys
      [ -d "$suites/$name" ] || { echo "$name $version 0 0 0 no suite in $suites" > "$d.line"; return; }
    else prepare "$name" > "$d.run" 2>&1 || { echo "$name $version 0 0 0 not prepared" > "$d.line"; return; }; fi
    SUITES=$suites OUT=$d timeout 900 bash "$ROOT/tests/sysaddons/run.sh" "$name" > "$d.run" 2>&1
    logs=("$d/$name.log"); how="$(grep -oE "status [0-9]+" "$d.run" | head -1) $(grep -oE 'skipped=[0-9]+' "$d.run" | head -1)"
  fi
  set -- $(tally "${logs[@]}")
  [ "$4" = 0 ] || how="$how cut"
  # A test that was left out is counted by the runner as one that passed.
  local out=0; [[ $how =~ skipped=([0-9]+) ]] && out=${BASH_REMATCH[1]}
  echo "$name $version $(($1 - out)) $(($2 - out)) $3 $how" > "$d.line"
}

# suites.mjs fetches the tests of its group once.
for name in "$@"; do
  if in_list "$name" "$SYS" && [ ! -d "$OUT/suites-sys/$name" ]; then node "$ROOT/tests/sysaddons/suites.mjs" "$OUT/suites-sys" > "$OUT/suites-sys.log" 2>&1 || cat "$OUT/suites-sys.log"; break; fi
done
for name in "$@"; do
  { if [ "$name" = bare ]; then runtime; else one "$name"; fi; cat "$R/$name.line"; } &
  while [ "$(jobs -r | wc -l)" -ge "${JOBS:-1}" ]; do wait -n; done
done
wait
for name in "$@"; do cat "$R/$name.line"; done > "$R/lines"
