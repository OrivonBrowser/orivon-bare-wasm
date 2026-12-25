#!/bin/bash
# gc-often.sh <n> <test> [argument]...: runs another script of tests/ with a program that collects at every n-th new object and overwrites what is freed, so that a value
# held without a reference fails where it is used: gc-often.sh 20 bare.sh. Needs dist/bare-asserts.wasm (scripts/build.sh --asserts) and SHIM. A collection takes 1 ms
# for each MB that is held, so a small n makes a test that creates much slow: at 20, two of bare.sh run out of their time, and at 1000 none.
set -eu
[ $# -ge 2 ] || { echo "usage: gc-often.sh <n> <test> [argument]..." >&2; exit 64; }
ROOT=$(cd "$(dirname "$0")/.." && pwd); every=$1 test=$2; shift 2
: "${SHIM:?SHIM names a checkout of orivon-shim}"
program=$ROOT/dist/bare-asserts.wasm; [ -f "$program" ] || { echo "no program at $program"; exit 1; }
# The same host, whose runner gives the program one thing more in its environment.
host=$(mktemp -d); trap 'rm -rf "$host"' EXIT; shim=$(realpath "$SHIM")
for entry in "$shim"/*; do [ "$(basename "$entry")" = scripts ] || ln -s "$entry" "$host/"; done
mkdir "$host/scripts"
echo "process.argv.splice(2, 0, '--env', 'QJS_GC_EVERY=$every'); await import('$shim/scripts/wasix-run.mjs')" > "$host/scripts/wasix-run.mjs"
SHIM=$host BARE=$program PROGRAM=$program bash "$ROOT/tests/$test" "$@"
