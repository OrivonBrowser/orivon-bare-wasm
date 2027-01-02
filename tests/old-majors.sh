#!/bin/bash
# old-majors.sh [<package>]...: what lets a worker have an old major of a linked add-on (plugin/majors.js). The last version of each major there, with its own tests, in the program: over the
# linked version's JavaScript for a major of `linked`, over the adapter of plugin/majors/ for one of `adapted`, and with its own JavaScript over the linked binding for a version of `own`, which then also must call the binding
# word for word as the linked version does. The tests that fail must be the ones old-majors.txt lists. Run it for every new program. Needs SHIM, npm and the network, the
# program and its packages/ (DIST, build/program) and build/needs-package (packaging/needs.mjs). PASS or FAIL is its last line.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd); DIST=${DIST:-$ROOT/build/program}; NEEDS=${NEEDS:-$ROOT/build/needs-package}; B=$ROOT/build/old-majors; LIST=$ROOT/tests/old-majors.txt
[ -d "$DIST/packages" ] && [ -d "$NEEDS" ] || { echo "no $DIST/packages or $NEEDS"; echo FAIL; exit 1; }
mkdir -p "$B"; bad=0
if [ ! -d "$B/node_modules/brittle" ]; then
  echo '{"private":true}' > "$B/package.json"
  (cd "$B" && npm i --no-audit --no-fund --ignore-scripts --legacy-peer-deps brittle@3.19.0 bare-abort-controller@1 > npm.log 2>&1) || { tail -3 "$B/npm.log"; echo FAIL; exit 1; }
fi
for from in "$NEEDS"/*/ "$DIST"/packages/*/; do name=$(node -p "require('$from/package.json').name"); rm -rf "$B/node_modules/$name"; mkdir -p "$(dirname "$B/node_modules/$name")"; cp -r "$from" "$B/node_modules/$name"; done

listed() { awk -F '\t' -v name="$1" -v file="$2" -v how="$3" '$1 == name && $2 == file && $3 == how { print $4 }' "$LIST" | sort; }

while read -r name version how; do
  [ $# = 0 ] || [[ " $* " = *" $name "* ]] || continue
  source=$B/source/$name-$version d=$B/run linked=$(node -p "require('$DIST/packages/$name/package.json').version")
  [ -f "$source/package.json" ] || { mkdir -p "$source" && curl -sSfL --retry 3 "https://codeload.github.com/holepunchto/$name/tar.gz/refs/tags/v$version" | tar xz -C "$source" --strip-components=1; } || { echo "$name $version: no source"; bad=1; continue; }
  rm -rf "$d"; mkdir -p "$d"
  if [ "$how" = own ]; then
    cp -r "$source/." "$d/"
    node -e "const f='$d/package.json',p=require(f);p.version='$linked';require('fs').writeFileSync(f,JSON.stringify(p))"
    node "$ROOT/tests/binding-calls.mjs" "$source" "$DIST/packages/$name" < /dev/null || { echo "$name $version: calls the binding in another way than $linked"; bad=1; }
  else
    cp -r "$DIST/packages/$name/." "$d/"; for one in test.js test; do [ ! -e "$source/$one" ] || cp -r "$source/$one" "$d/"; done
    [ "${how%% *}" != adapted ] || { mv "$d/index.js" "$d/linked-index.js"; cp "$ROOT/plugin/majors/${how#* }" "$d/index.js"; }
  fi
  # The test runner has the linked version for itself.
  cp -al "$B/node_modules" "$d/node_modules"
  for file in $(cd "$d" && if [ -f test.js ]; then echo test.js; else ls test/*.js | grep -v '/helpers.js$'; fi); do
    # slice() of a Bare Buffer is a copy, as a Uint8Array's is, and these tests write through it as Node lets them. Nor is there a fork for the ones left out.
    case $name/$file in
      sodium-native/test/crypto_secretbox.js | sodium-native/test/crypto_stream*) sed -i 's/\.slice(/.subarray(/g' "$d/$file" ;;
      sodium-native/test/memory.js) sed -i 's/^const fork = .*/const fork = undefined/' "$d/$file" ;;
    esac
    while read -r test; do [ -z "$test" ] || sed -i "s/^test('$test'/test.skip('$test'/" "$d/$file"; done <<< "$(listed "$name $version" "$file" 'left out')"
    log=$B/$name-$version-$(basename "${file%.js}").log
    timeout 300 "$ROOT/scripts/run.sh" --dir "$d" "$DIST/bare.wasm" "/$file" > "$log" 2>&1 < /dev/null
    echo "$name $version ($how) $file: $(grep -E '^# (tests|asserts) =' "$log" | tr '\n' ' ')"
    failed=$(grep -E '^not ok [0-9]+ - ' "$log" | sed -E 's/^not ok [0-9]+ - //; s/ # time = .*//' | sort)
    grep -q '^# tests =' "$log" || { echo "  it did not reach its end"; tail -5 "$log"; bad=1; continue; }
    [ "$failed" = "$(listed "$name $version" "$file" fails)" ] || { diff <(listed "$name $version" "$file" fails) <(echo "$failed") | sed 's/^/  /'; bad=1; }
  done
  rm -rf "$d"
done < <(node --input-type=module -e "
import { MAJORS } from '$ROOT/plugin/majors.js'
import { execFileSync } from 'node:child_process'
for (const [name, { linked = [], own = {}, adapted = {} }] of Object.entries(MAJORS)) {
  const last = (major) => versions.filter((one) => one.startsWith(major + '.') && !one.includes('-')).at(-1)
  const versions = linked.length + Object.keys(adapted).length === 0 ? [] : [JSON.parse(execFileSync('npm', ['view', name, 'versions', '--json'], { encoding: 'utf8' }))].flat()
  for (const major of linked) console.log(name, last(major), 'linked')
  for (const [major, file] of Object.entries(adapted)) console.log(name, last(major), 'adapted', file)
  for (const version of Object.keys(own)) console.log(name, version, 'own')
}")
[ $bad = 0 ] && echo PASS || { echo FAIL; exit 1; }
