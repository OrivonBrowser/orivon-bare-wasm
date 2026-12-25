#!/bin/bash
# run.sh <suite> <part>: one slice of a public suite, as `list` names it (suite, part, then the programs' prefixes). Results go to
# build/orivon-tests/part-<suite>-<part>.log, a program already there is not run again, and it starts none after SUITE_SECONDS
# (450): run it again while it prints MORE. A program that holds more than 2 GB is ended.
set -u
ROOT=$(cd "$(dirname "$0")/../../.." && pwd); suite=${1:?suite} part=${2:?part}
read -ra words <<< "$(grep "^$suite $part " "$ROOT/libc/suites/parts/list")"
[ ${#words[@]} -gt 2 ] || { echo "no part $suite $part in the list"; exit 1; }
mkdir -p "$ROOT/build/orivon-tests"
( while sleep 3; do ps -eo pid=,rss=,args= | awk -v at="$ROOT/build/orivon-tests" '$2 > 2000000 && (index($0, at) || $3 == "../linux-program") { print $1 }' | xargs -r kill -9; done ) &
watch=$!
SUITE_LOG=$ROOT/build/orivon-tests/part-$suite-$part.log SUITE_SECONDS=${SUITE_SECONDS:-450} JOBS=${JOBS:-3} timeout 900 bash "$ROOT/libc/test.sh" --suite "$suite" "${words[@]:2}"
status=$?
kill $watch 2> /dev/null
exit $status
