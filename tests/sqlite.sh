#!/bin/bash
# sqlite.sh: a database of bare-sqlite in a file holds what it is given while threads and programs write to it at once, and when the one that writes is killed:
# tests/sqlite/. Its own suite uses one connection at a time. BARE names another program to try. Needs src/ and SHIM.
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}
. "$ROOT/tests/program.sh"; runs_in "$BARE"
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
cp "$ROOT"/tests/sqlite/*.js "$work/"; cp "$BARE" "$work/program.wasm"
node "$ROOT/tests/lay-modules.mjs" "$work" bare-sqlite bare-subprocess bare-thread bare-fs bare-os bare-path > /dev/null
failed=0
check() { # name, wanted
  local got; got=$(timeout 120 "$ROOT/scripts/run.sh" --dir "$work" --argv0 /program.wasm "$work/program.wasm" "/$1.js" 2>&1 < /dev/null; echo "status $?")
  if [ "$got" = "$2" ]; then echo "$1: ok"; else failed=1; echo "$1: wrong"; diff <(echo "$2") <(echo "$got") | cut -c1-200 | head -20; fi
}
check shared "delete exits 0 0 rows 200 of 5 total 200 ok true true
after a kill 0 ok
left delete.db
truncate exits 0 0 rows 200 of 5 total 200 ok true true
after a kill 0 ok
left truncate.db
status 0"
check wal 'shared ["delete"]
alone ["exclusive"] ["wal"]
beside the file true
again ["exclusive"] [1,2] ["delete"]
without the log [1,2] ["ok"]
status 0'
[ $failed = 0 ] && echo "sqlite: PASS, $RAN" || echo "sqlite: FAIL, $RAN"
exit $failed
