#!/bin/bash
# command-line.sh: the program takes the command line of the `bare` command, and leaves what follows a script to the script. Each line of arguments is
# given to native Bare (BARE_NATIVE) and to bare.wasm (BARE), from a folder that holds a.js; both must print the same and end alike. Needs SHIM.
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}
: "${SHIM:?SHIM names a checkout of orivon-shim}" "${BARE_NATIVE:?BARE_NATIVE names a native bare}"
prlimit --pid $$ --core=1:1 2> /dev/null || ulimit -c 0
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
echo 'console.log(Bare.argv.slice(2).join(" "))' > "$d/a.js"
bad=0
check () {
  local native wasm
  native=$(cd "$d" && timeout 60 "$BARE_NATIVE" "$@" 2> /dev/null < /dev/null; echo "status $?")
  wasm=$(timeout 120 "$ROOT/scripts/run.sh" --dir "$d" "$BARE" "$@" 2> /dev/null < /dev/null; echo "status $?")
  if [ "$native" = "$wasm" ]; then echo "same       $*"; else echo "DIFFERENT  $*"; diff <(echo "$native") <(echo "$wasm") | sed 's/^/             /'; bad=1; fi
}
check -p '"hello"'
check -e 'console.log(1 + 1)'
check --print '2 * 3'
check --version
check --bogus
check a.js
check a.js -e x --version --inspect
[ $bad = 0 ] && echo "command line: PASS" || { echo "command line: FAIL"; exit 1; }
