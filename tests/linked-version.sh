#!/bin/bash
# Which linked add-on answers a package: the one of its very version, and no other, as an add-on only fits the JavaScript it is published with. The error names
# the version that is linked. The same in a bundle. Needs SHIM, and scripts/build.sh to have run.
set -u; export LC_ALL=C
ROOT=$(cd "$(dirname "$0")/.." && pwd); BARE=${BARE:-$ROOT/dist/bare.wasm}
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
node "$ROOT/tests/lay-modules.mjs" "$work" bare-os > /dev/null
linked=$(node -p "require('$work/node_modules/bare-os/package.json').version"); major=${linked%%.*}
cat > "$work/ask.js" <<'JS'
try {
  const os = require('bare-os')
  console.log('answers', typeof os.platform())
} catch (err) {
  console.log((err.cause || err).message.split('\n').filter((line) => !line.startsWith('- ')).join(' | '))
  console.log(err.code)
}
JS
run() { timeout 60 "$ROOT/scripts/run.sh" --dir "$work" "$BARE" "$1" 2>&1; }
version() { node -e "const fs=require('fs'),f='$work/node_modules/bare-os/package.json',p=JSON.parse(fs.readFileSync(f));p.version='$1';fs.writeFileSync(f,JSON.stringify(p))"; }
failed=0
check() { # name, wanted, got
  if [ "$2" = "$3" ]; then echo "$1: ok"; else failed=1; echo "$1: wrong"; diff <(echo "$2") <(echo "$3"); fi
}
bundle() { node "$ROOT/src/.bundler/node_modules/cmake-bare-bundle/bundle.js" "$work/ask.js" "$work/ask.bundle" "$ROOT/bare/addons.json" wasix-wasm32 0 0; run /ask.bundle; }

check "the linked version" "answers string" "$(run /ask.js)"
check "the linked version, in a bundle" "answers string" "$(cd "$work" && bundle)"
for other in $major.0.0 $major.99.0 $((major + 1)).0.0; do
  version $other
  check "version $other" "ADDON_NOT_FOUND: Cannot find addon '.' imported from 'file:///node_modules/bare-os/binding.js' | Candidates: | Linked into this program is bare-os@$linked: the package has to be installed at that version
ADDON_NOT_FOUND" "$(run /ask.js)"
  check "version $other, in a bundle" "No addon registered for 'bare-os@$other'. Linked into this program is 'bare-os@$linked': the package has to be installed at that version
CANNOT_LOAD" "$(cd "$work" && bundle)"
done
sed -i 's/"name":"bare-os"/"name":"bare-elsewhere"/' "$work/node_modules/bare-os/package.json"
check "an add-on that is not linked" "ADDON_NOT_FOUND: Cannot find addon '.' imported from 'file:///node_modules/bare-os/binding.js' | Candidates: | It is not linked into this program
ADDON_NOT_FOUND" "$(run /ask.js)"
[ $failed = 0 ] && echo "linked-version: PASS" || echo "linked-version: FAIL"
exit $failed
