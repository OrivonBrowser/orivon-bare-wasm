#!/bin/bash
# suites.sh [<add-on>]...: each package's own test suite in Node, natively and over the add-on of page/build.sh, file by file.
# udx-native runs a third time with sockets that open late, as a page's do. The tests that fail must be the ones page/tests/differences.txt lists,
# with their reasons: one that is new, and one that passes again, is a FAIL. One whose failure ends its file is left out after that, so that the rest
# runs. Needs the sources (page/fetch.mjs), the add-ons (page/build.sh) and the packages' published prebuilds, which it fetches. PASS or FAIL is its last line.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd); B=$ROOT/build/tests
WITH=(--no-warnings --experimental-wasm-exnref) # Node 24 knows the encoding of exceptions this compiler writes only when it is told to
mkdir -p "$B"
bad=0

lay() { # <name>
  local d=$B/$1 version
  [ -d "$d/node_modules" ] && return
  rm -rf "$d"; cp -a "$ROOT/page/src/$1" "$d"
  version=$(node -p "require('$d/package.json').version")
  curl -sSfL "$(npm view "$1@$version" dist.tarball)" | tar xz -C "$d" --strip-components=1 "package/prebuilds/$(node -p '`${process.platform}-${process.arch}`')" || return 1
  local binding=binding.js; [ -f "$d/$binding" ] || binding=lib/binding/node.js
  mv "$d/$binding" "$d/${binding%.js}.native.js"
  echo "module.exports = process.env.PAGE ? require('$ROOT/page/tests/binding-$1.cjs') : require('./$(basename "${binding%.js}").native.js')" > "$d/$binding"
  # A Node that a test starts has to know what the one it runs in was told (WITH).
  sed -i 's/spawn(runtime, \[/spawn(runtime, [...(process.execArgv ?? []), /' "$d"/test/*.js 2> /dev/null
  (cd "$d" && npm i --no-audit --no-fund --ignore-scripts --legacy-peer-deps > npm.log 2>&1)
}

listed() { awk -F '\t' -v name="$1" -v file="$2" -v how="$3" '$1 == name && $2 == file && $3 == how { print $4 }' "$ROOT/page/tests/differences.txt" | sort; }

run() { # <name> <mode> <file>: the tally, and each test that failed and is not listed
  local d=$B/$1 file=$3 log status failed ends
  log=$B/$1-$2-$(basename "${3%.*}").log
  if [ "$2" != native ]; then
    ends=$(listed "$1" "$3" ends)
    if [ -n "$ends" ]; then
      file=${3%.js}.rest.js
      cp "$d/$3" "$d/$file"
      while read -r test; do sed -i "s/^test('$test'/test.skip('$test'/" "$d/$file"; done <<< "$ends"
    fi
  fi
  (cd "$d" && case $2 in
    native) timeout 300 node "$file" ;;
    page) PAGE=1 timeout 300 node "${WITH[@]}" "$file" ;;
    later) PAGE=1 LATER=1 timeout 300 node "${WITH[@]}" "$file" ;;
  esac) > "$log" 2>&1
  status=$?
  [ "$file" = "$3" ] || rm "$d/$file"
  echo "$1 $3 $2: status $status $(grep -E '^# (tests|asserts|time) =' "$log" | tr '\n' ' ')"
  # A file that did not reach its tally ended before its tests did.
  grep -q '^# tests =' "$log" || return 1
  [ "$2" != native ] || return $status
  failed=$(grep -E '^not ok [0-9]+ - ' "$log" | sed -E 's/^not ok [0-9]+ - //; s/ # time = .*//' | sort)
  [ "$failed" = "$(listed "$1" "$3" fails)" ] || { diff <(listed "$1" "$3" fails) <(echo "$failed") | sed 's/^/  /'; return 1; }
}

[ $# -gt 0 ] || set -- crc-native quickbit-native rabin-native simdle-native sodium-native udx-native
for name in "$@"; do
  lay "$name" || { echo "$name: not laid out"; bad=1; continue; }
  modes="native page"; [ "$name" = udx-native ] && modes="native page later"
  for file in $(cd "$B/$name" && { ls test/*.js 2> /dev/null | grep -v '/all.js$\|/helpers.js$' || ls test.js test.mjs 2> /dev/null; }); do
    for mode in $modes; do
      run "$name" "$mode" "$file" || bad=1
    done
  done
done
# These suites are short: the same calls natively and as a page has them, over random input.
if [[ " $* " = *" crc-native quickbit-native rabin-native simdle-native "* ]]; then node "${WITH[@]}" "$ROOT/page/tests/agree.cjs" "$B" || bad=1; fi
[ $bad = 0 ] && echo PASS || { echo FAIL; exit 1; }
