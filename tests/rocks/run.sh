#!/bin/bash
# run.sh <step>...: RocksDB without Bare. Steps: full large crowded locked killed own (all of them without one). Prints PASS or FAIL for each.
#   ROCKS   the folder tests/rocks/build.sh made (build/rocks, or build/rocks-native for this computer's own build)
#   SHIM    as scripts/run.sh wants it, for WASIX
#   KILLS   how often `killed` kills it (10)
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd); ROCKS=${ROCKS:-$ROOT/build/rocks}
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
red=0
if [ -e "$ROCKS/drive.wasm" ]; then
  # program <folder> <name> <args...>: on the host, whose `/` is the folder
  program () { local dir=$1 name=$2; shift 2; exec "$ROOT/scripts/run.sh" --dir "$dir" "$ROCKS/$name.wasm" "$@"; }
else
  program () { local dir=$1 name=$2; shift 2; cd "$dir" && exec "$ROCKS/$name" "$@"; }
fi
# Through a pipe: scripts/run.sh's runner cannot end cleanly when its standard input is a file or /dev/null.
drive () { : | ( program "$work" drive "$@" ); }
say () { if [ "$2" = 0 ]; then echo "$1: PASS"; else echo "$1: FAIL"; red=1; fi; }

full () { drive full db ${FULL_ARGS:-} > "$work/out" 2>&1; local rc=$?; cat "$work/out"; grep -q ^PASS "$work/out" && [ $rc = 0 ]; say full $?; }
large () { drive large big > "$work/out" 2>&1; local rc=$?; tail -5 "$work/out"; grep -q ^PASS "$work/out" && [ $rc = 0 ]; say large $?; }
# As often as CROWDED says (10): what goes wrong there is a matter of chance.
crowded () {
  local n rc=0
  for n in $(seq "${CROWDED:-10}"); do
    drive crowded "crowd$n" > "$work/out" 2>&1 && grep -q ^PASS "$work/out" || { rc=1; echo "crowded $n: $(grep -vE '^ *at ' "$work/out" | tail -3 | tr '\n' ' ')"; }
    rm -rf "$work"/crowd*
  done
  say crowded $rc
}

locked () {
  # Both in one family of programs: scripts/run.sh gives each run a kernel of its own, and kernels meet only through a browser's Web Locks.
  local self; if [ -e "$ROCKS/drive.wasm" ]; then self=/drive.wasm; cp "$ROCKS/drive.wasm" "$work/"; else self=$ROCKS/drive; fi
  drive pair shared "$self" > "$work/out" 2>&1; local rc=$?; tail -5 "$work/out"
  grep -q ^PASS "$work/out" && [ $rc = 0 ]; say locked $?
}

# A new database after every third kill: checking reads back every key there is.
killed () {
  local n rc=0 pid synced
  for n in $(seq "${KILLS:-10}"); do
    # In a process group of its own, so that everything the program is goes at once.
    export -f program; export ROOT ROCKS work
    setsid bash -c 'program "$work" drive crash kill'$(((n - 1) / 3)) > "$work/crash" 2>&1 & pid=$!
    for _ in $(seq 200); do grep -q synced "$work/crash" && break; sleep 0.05; done
    sleep "0.$((RANDOM % 900 + 100))"
    kill -9 -- -$pid; wait $pid 2> /dev/null
    synced=$(sed -n 's/^synced \([0-9]*\)$/\1/p' "$work/crash" | sed '$!d')
    t=$SECONDS; [ -n "$synced" ] || { echo "kill $n: nothing was written"; tail -5 "$work/crash"; rc=1; break; }
    drive verify "kill$(((n - 1) / 3))" "synced=$synced" > "$work/out" 2>&1 || rc=1
    echo "kill $n: $(tail -1 "$work/out"), checked in $((SECONDS - t)) s"
    [ $rc = 0 ] || { tail -30 "$work/out"; break; }
  done
  say killed $rc
}

own () {
  local t name out bad=0 count=0
  for t in "$ROOT"/src/librocksdb/test/*.c; do
    name=$(basename "$t" .c); count=$((count + 1)); out=$work/own-$name; mkdir -p "$out/test/fixtures"
    cp -r "$ROOT/src/librocksdb/test/fixtures/." "$out/test/fixtures/"
    : | ( timeout 60 bash -c "$(declare -f program); ROOT='$ROOT' ROCKS='$ROCKS'; program '$out' own-$name" ) > "$out.log" 2>&1
    local rc=$?; [ $rc = 0 ] || { bad=$((bad + 1)); echo "own $name: status $rc: $(tail -2 "$out.log" | tr '\n' ' ' | cut -c1-300)"; }
    rm -rf "$out"
  done
  echo "own: $((count - bad)) of $count"
  say own $((bad > 0))
}

[ $# = 0 ] && set -- full large crowded locked killed own
for step in "$@"; do "$step"; done
exit $red
