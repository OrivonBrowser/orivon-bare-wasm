#!/bin/bash
# bytecode.sh [folder]: the engine reads a script from its bytecode as it compiles it from source: the same text of each function, stack, lines and import().
# With a folder, it also compiles every .js of it both ways and says how long each takes. Needs a build of the program (scripts/build.sh), and SHIM.
# What the program itself runs from bytecode is in tests/precompiled.sh.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd); . "$ROOT/scripts/env.sh"
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; deps=$ROOT/build/bare/_deps S=$ROOT/src
wasixcc -O2 -I"$S/libjs/include" -I"$S/libuv/include" -I"$S/libutf/include" "$ROOT/tests/bytecode/bytecode.c" "$ROOT/bare/tags.s" "$deps/github+holepunchto+libqjs-build/libjs.a" \
  "$deps/github+libuv+libuv-build/libuv.a" "$deps/github+holepunchto+libutf-build/libutf.a" -lpthread -sMODULE_KIND=static-main -o "$work/bytecode.wasm" 2> "$work/cc" ||
  { grep error "$work/cc"; echo "bytecode: FAIL"; exit 1; }
cp "$ROOT/tests/bytecode/case.js" "$work/"
failed=0
echo /case.js | timeout 60 "$ROOT/scripts/run.sh" --dir "$work" "$work/bytecode.wasm" --call || failed=1
if [ $# -gt 0 ]; then
  mkdir "$work/files"; i=0
  while read -r file; do i=$((i + 1)); cp "$file" "$work/files/$i.js"; echo "/files/$i.js"; done < <(find "$(realpath "$1")" -name '*.js' -size +0) > "$work/list"
  timeout 120 "$ROOT/scripts/run.sh" --dir "$work" "$work/bytecode.wasm" < "$work/list" || failed=1
fi
[ $failed = 0 ] && echo "bytecode: PASS" || { echo "bytecode: FAIL"; exit 1; }
