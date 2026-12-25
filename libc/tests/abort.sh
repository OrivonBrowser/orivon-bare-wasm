#!/bin/bash
# abort.sh [folder]: builds abort.c into <folder>/abort.wasm (build/tests) and runs each of its cases, with the status and output Linux gives.
# Needs scripts/env.sh sourced and SHIM.
set -u
here=$(cd "$(dirname "$0")" && pwd); root=$(cd "$here/../.." && pwd); out=${1:-$root/build/tests}
mkdir -p "$out"
wasixcc -O1 "$here/abort.c" -o "$out/abort.wasm" || exit 2
failed=0
# case, status, everything it writes
while IFS='|' read -r name status said; do
  got=$(cd "$out" && timeout 30 bash "$root/scripts/run.sh" abort.wasm "$name" 2>&1 < /dev/null); rc=$?
  if [ $rc = "$status" ] && [ "$got" = "$said" ]; then echo "ok   $name"
  else echo "FAIL $name: status $rc (want $status), said: $(echo "$got" | tr '\n' '/' | cut -c1-200)"; failed=1; fi
done <<'CASES'
nested|0|handler ran twice
blocked|0|handler ran
returns|134|handler ran
ignored|134|
plain|134|
raise|143|
kill|143|
CASES
[ $failed = 0 ] && echo "RESULT PASS" || echo "RESULT FAIL"
exit $failed
