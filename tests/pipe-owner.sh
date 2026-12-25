#!/bin/bash
# pipe-owner.sh: a pipe server that serves only its own user serves a client of the same program: tests/pipe-owner/. BARE names another program to try.
# Needs src/ and SHIM.
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}
. "$ROOT/tests/program.sh"; runs_in "$BARE"
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
cp "$ROOT"/tests/pipe-owner/*.js "$work/"
node "$ROOT/tests/lay-modules.mjs" "$work" bare-pipe > /dev/null
failed=0
check() { # name, wanted
  local got; got=$(timeout 60 "$ROOT/scripts/run.sh" --dir "$work" "$BARE" "/$1.js" 2>&1 < /dev/null; echo "status $?")
  if [ "$got" = "$2" ]; then echo "$1: ok"; else failed=1; echo "$1: wrong"; diff <(echo "$2") <(echo "$got"); fi
}
check owner "peer is this user number
server got ping
client got pong
status 0"
[ $failed = 0 ] && echo "pipe-owner: PASS, $RAN" || echo "pipe-owner: FAIL, $RAN"
exit $failed
