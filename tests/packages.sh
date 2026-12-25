#!/bin/bash
# packages.sh: dist/packages/ holds every add-on that the program says is linked in, at that version, and its JavaScript is what npm publishes at that version. PACKAGES
# names the ones compared with npm (bare-fs udx-native sodium-native); one whose JavaScript this repository patches differs. Needs SHIM, npm, and scripts/build.sh to have run.
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}; P=$ROOT/dist/packages
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; failed=0
"$ROOT/scripts/run.sh" "$BARE" --linked > "$work/linked" 2> /dev/null
for d in "$P"/*/; do echo "$(basename "$d")@$(node -p "require('$d/package.json').version")"; done | sort > "$work/there"
if [ -s "$work/linked" ] && diff <(sort "$work/linked") "$work/there"; then echo "$(wc -l < "$work/there") packages, the ones linked in"; else failed=1; echo "dist/packages is not what is linked in"; fi
# dist/linked.json (INTERFACES.md, C7): the program's hash, Bare's version and what it says is linked in.
node - "$BARE" "$ROOT" "$work/linked" <<'JS' || { failed=1; echo "dist/linked.json is not of this program"; }
const [bare, root, said] = process.argv.slice(2), fs = require('fs'), path = require('path')
const listed = JSON.parse(fs.readFileSync(path.join(path.dirname(bare), 'linked.json'), 'utf8'))
const sha256 = require('crypto').createHash('sha256').update(fs.readFileSync(bare)).digest('hex')
const version = require(path.join(root, 'deps.json')).libraries.bare.ref.slice(1)
if (listed.sha256 !== sha256 || listed.bare !== version || listed.linked.join('\n') !== fs.readFileSync(said, 'utf8').trim()) process.exit(1)
JS
for d in "$P"/*/; do ls "$d" | grep -qi '^licen[cs]e' || { failed=1; echo "$(basename "$d"): no licence"; }; done
find "$P" \( -name '*.c' -o -name '*.cc' -o -name '*.h' -o -name '*.bare' -o -name '*.node' -o -name CMakeLists.txt \) | grep . && { failed=1; echo "^ not wanted"; }
code () { (cd "$1" && find . -type f \( -name '*.js' -o -name '*.cjs' -o -name '*.mjs' -o -name '*.json' -o -name '*.ts' \) -not -path './prebuilds/*' -not -path './test/*' -not -name 'test.js' | sort | xargs sha256sum); }
for name in ${PACKAGES:-bare-fs udx-native sodium-native}; do
  d=$P/$(echo "${name#@}" | sed 's#/#__#'); version=$(node -p "require('$d/package.json').version"); mkdir "$work/$(basename "$d")"
  curl -sSfL "$(npm view "$name@$version" dist.tarball)" | tar xz -C "$work/$(basename "$d")" --strip-components=1 || { failed=1; echo "$name: npm has no $version"; continue; }
  if diff <(code "$work/$(basename "$d")") <(code "$d"); then echo "$name@$version: the $(code "$d" | wc -l) files that npm publishes"; else failed=1; echo "$name@$version: not the same"; fi
done
[ $failed = 0 ] && echo "packages: PASS" || echo "packages: FAIL"
exit $failed
