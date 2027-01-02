#!/bin/bash
# files.sh <files>: real files through the add-ons in the pack's program and in native Bare, side by side: what came out (the same hash or not), the
# time of each step and the most memory the whole run held. <files> is what tests/files-make.sh made. Needs SHIM, scripts/env.sh's node,
# NATIVE_BARE=<a native bare>, and dist/ built with BW_MORE=packs/media. PASS when every step ran; a hash that differs is printed as `differs`.
set -u; export LC_ALL=C
PACK=$(cd "$(dirname "$0")/.." && pwd); ROOT=$(cd "$PACK/../.." && pwd); FILES=$(cd "$1" && pwd)
W=${OUT:-$ROOT/build/media-files}; rm -rf "$W"; mkdir -p "$W/app/files" "$W/app/out-wasix" "$W/app/out-native"
cp "$PACK/tests/files-app.js" "$W/app/app.js"; cp "$FILES"/* "$W/app/files/"
deps=$(node -p "require('$PACK/dist/linked.json').linked.filter((one) => /^bare-(fs|path|crypto|jpeg|png|webp|gif|tiff|heif|svg|exif|image-resample|ffmpeg)@/.test(one)).join(' ')")
(cd "$W/app" && echo '{"private":true}' > package.json && npm i --no-audit --no-fund $deps > npm.log 2>&1) || { echo "npm failed, $W/app/npm.log"; exit 1; }
(cd "$W/app" && /usr/bin/time -f '%M %e' -o "$W/native.time" timeout 900 "${NATIVE_BARE:?}" app.js files out-native > "$W/native.tsv" 2> "$W/native.err")
native=$?
/usr/bin/time -f '%M %e' -o "$W/wasix.time" timeout 900 "$ROOT/scripts/run.sh" --dir "$W" --cwd /app "$PACK/dist/bare.wasm" /app/app.js /app/files /app/out-wasix > "$W/wasix.tsv" 2> "$W/wasix.err"
wasix=$?
node - "$W" <<'JS'
const fs = require('fs')
const [w] = process.argv.slice(2)
const read = (side) => new Map(fs.readFileSync(`${w}/${side}.tsv`, 'utf8').trim().split('\n').map((line) => line.split('\t')).map(([name, said, ms]) => [name, { said, ms }]))
const native = read('native'); const wasix = read('wasix')
console.log('| Step | Result | Native ms | Here ms |\n|---|---|---|---|')
for (const [name, one] of native) {
  const here = wasix.get(name)
  console.log(`| ${name} | ${here === undefined ? 'did not run' : here.said === one.said ? `same: ${one.said}` : `differs: ${one.said} / ${here.said}`} | ${one.ms} | ${here?.ms ?? ''} |`)
}
// Sound decoders compute in floating point: how far apart the samples are.
for (const file of fs.readdirSync(`${w}/app/out-native`)) {
  const a = fs.readFileSync(`${w}/app/out-native/${file}`); const b = fs.readFileSync(`${w}/app/out-wasix/${file}`)
  let most = 0
  for (let at = 0; at + 4 <= Math.min(a.length, b.length); at += 4) most = Math.max(most, Math.abs(a.readFloatLE(at) - b.readFloatLE(at)))
  console.log(`${file}: ${a.length} and ${b.length} bytes, largest difference of a sample ${most.toExponential(2)}`)
}
for (const side of ['native', 'wasix']) { const [kb, s] = fs.readFileSync(`${w}/${side}.time`, 'utf8').trim().split('\n').pop().split(' '); console.log(`${side}: ${Math.round(kb / 1024)} MB at most, ${s} s`) }
JS
steps=$(grep -c . "$W/native.tsv")
if [ $native = 0 ] && [ $wasix = 0 ] && [ "$(grep -c . "$W/wasix.tsv")" = "$steps" ] && ! grep -q ERROR "$W/wasix.tsv"; then echo "files: PASS"; else echo "files: FAIL (native $native, wasix $wasix)"; tail -20 "$W/wasix.err"; exit 1; fi
