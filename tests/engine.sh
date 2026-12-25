#!/bin/bash
# engine.sh: what add-ons ask of the engine and libqjs answers as V8 does: the realm an object was made in (bare-realm), gc() with --expose-gc, and the garbage
# collections (bare-performance), of which most look only at what is young: tests/engine/. BARE names another program to try. Needs src/ and SHIM.
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}
. "$ROOT/tests/program.sh"; runs_in "$BARE"
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
cp "$ROOT"/tests/engine/*.js "$work/"
node "$ROOT/tests/lay-modules.mjs" "$work" bare-realm bare-performance bare-events > /dev/null
failed=0
check() { # name, wanted, option of the program...
  local got name=$1 wanted=$2; shift 2
  got=$(timeout 60 "$ROOT/scripts/run.sh" --dir "$work" "$BARE" "$@" "/${name%% *}.js" 2>&1 < /dev/null; echo "status $?")
  if [ "$got" = "$wanted" ]; then echo "$name: ok"; else failed=1; echo "$name: wrong"; diff <(echo "$wanted") <(echo "$got") | cut -c1-200 | head -40; fi
}
check realm "[object Object] [object Object]
true false
thrown 400 whole 400
every object is of its realm
status 0"
check gc "gc undefined undefined undefined undefined
status 0"
check "gc with --expose-gc" "gc function true true false
in a realm function
in a thread function
returns undefined undefined undefined undefined
throws mine
collected undefined
finalized a cycle
collected undefined
finalized a young cycle
a promise true undefined
status 0" --expose-gc
check entries "entries as they should be
young many times everything once at most
after disconnect() 0 300000
status 0"
[ $failed = 0 ] && echo "engine: PASS, $RAN" || echo "engine: FAIL, $RAN"
exit $failed
