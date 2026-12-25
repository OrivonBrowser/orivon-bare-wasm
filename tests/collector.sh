#!/bin/bash
# collector.sh [name]...: what a script drops is freed while it runs, also what refers to itself: tests/collector/. The engine sees to that by itself, once it holds
# half as much again as after the last time. V8 promises less: it may keep what is old for as long as there is room. BARE names another program to try. Needs src/
# and SHIM.
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}
. "$ROOT/tests/program.sh"; runs_in "$BARE"
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
cp "$ROOT"/tests/collector/*.js "$work/"
node "$ROOT/tests/lay-modules.mjs" "$work" bare-os bare-events bare-realm bare-abort-controller bare-url > /dev/null
failed=0
for file in "$work"/*.js; do
  name=$(basename "$file" .js)
  [ $# = 0 ] || [[ " $* " == *" $name "* ]] || continue
  timeout 60 "$ROOT/scripts/run.sh" --dir "$work" "$BARE" "/$name.js" > "$work/out" 2>&1 < /dev/null; status=$?
  sed "s/^/$name: /" "$work/out"
  if [ $status != 0 ] || ! grep -q '^ok' "$work/out" || grep -qv '^ok' "$work/out"; then echo "$name: status $status, FAILED"; failed=1; fi
done
[ $failed = 0 ] && echo "collector: PASS, $RAN" || echo "collector: FAIL, $RAN"
exit $failed
