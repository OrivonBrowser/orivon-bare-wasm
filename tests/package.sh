#!/bin/bash
# package.sh: the npm package installs in an empty folder, holds the program, the plugin and the licences, the plugin loads from there and the program runs from it.
# The install takes the plugin's three dependencies from npm's cache or the registry. TARBALL names the package (else the one packaging/pack.mjs left in build/package/). Needs SHIM, as scripts/run.sh does, and npm.
# MORE=<pack> is for the package of a pack (bare/README.md), which TARBALL or build/package-<its name>/ holds: it is installed with this repository's own package, its plugin loaded and its program run.
# PINNED=1 is for the program packaging/program.mjs laid out: the headers that were compiled in were judged where it was built, and what is laid beside the add-ons comes from npm, as there is no src/ here.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd); MORE=${MORE:-}; [ -z "$MORE" ] || MORE=$(cd "$MORE" && pwd)
BASE=$(ls "$ROOT"/build/package/*.tgz 2>/dev/null | head -1)
if [ -n "$MORE" ]; then
  TARBALL=${TARBALL:-$(ls "$ROOT/build/package-$(basename "$MORE")"/*.tgz 2>/dev/null | head -1)} pinned=$MORE/program.json name=$(node -p "require('$MORE/package.json').name")
  [ -f "$BASE" ] || { echo "no package of this repository beside the pack's: node packaging/pack.mjs"; echo "package: FAIL"; exit 1; }
else
  TARBALL=${TARBALL:-$BASE} pinned=$ROOT/packaging/program.json name=orivon-bare-wasm
fi
[ -f "$TARBALL" ] || { echo "no package: node packaging/pack.mjs${MORE:+ --more $MORE}"; echo "package: FAIL"; exit 1; }
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
fail() { echo "$1"; echo "package: FAIL"; exit 1; }
node --test "$ROOT/tests/notices.test.mjs" > "$work/unit" 2>&1 || { tail -40 "$work/unit"; fail "the gathering of licences does not refuse what it must"; }
if [ -n "${PINNED:-}" ]; then
  want=$(node -p "require('$pinned').sha256"); got=$(tar -xzOf "$TARBALL" package/bare.wasm | sha256sum | cut -d' ' -f1)
  [ "$got" = "$want" ] || fail "the package holds the program $got, and $pinned pins $want"
  echo "the pinned program: its headers were judged where it was built"
else
# The notices leave Linux's headers out (packaging/parts.json), which holds only while nothing in the program includes one.
ninja -C "$ROOT/build/bare" -t deps > "$work/deps" 2> "$work/deps.err" && grep -q '/include/' "$work/deps" || fail "the headers that were compiled in cannot be listed: build the program first"
grep -E '(sysroot[^ ]*/include/(wasm32-wasi/)?|libc/orivon/uapi/include/)(linux|asm|asm-generic|mtd)/' "$work/deps" | sort -u | head -5 > "$work/linux"
[ ! -s "$work/linux" ] || { cat "$work/linux"; fail "a header of Linux is compiled into the program, and the notices leave them out"; }
fi
mkdir "$work/app" "$work/run"; echo '{"name":"app","version":"1.0.0"}' > "$work/app/package.json"
npm --prefix "$work/app" install --prefer-offline --legacy-peer-deps --ignore-scripts --no-audit --no-fund "$TARBALL" ${MORE:+"$BASE"} > "$work/npm" 2>&1 || { tail -20 "$work/npm"; fail "npm cannot install it"; }
# The way a site's build finds it: the program by its name in the package, linked.json and packages/ beside it.
(cd "$work/app" && NAME="$name" node - <<'JS'
const { createHash } = require('node:crypto')
const { existsSync, readdirSync, readFileSync } = require('node:fs')
const { dirname, join } = require('node:path')
const program = require('node:module').createRequire(join(process.cwd(), 'x.js')).resolve(`${process.env.NAME}/bare.wasm`)
const beside = dirname(program)
const listed = JSON.parse(readFileSync(join(beside, 'linked.json'), 'utf8'))
const fail = (why) => { console.log(why); process.exit(1) }
if (createHash('sha256').update(readFileSync(program)).digest('hex') !== listed.sha256) fail('linked.json has another hash than the program')
const held = readdirSync(join(beside, 'packages')).map((name) => `${name}@${require(join(beside, 'packages', name, 'package.json')).version}`)
if (held.sort().join() !== [...listed.linked].sort().join()) fail('packages/ is not what linked.json lists')
if (!existsSync(join(beside, 'README.md'))) fail('no README')
// What the linked packages depend on is there too, in this package or, for a pack's, in the one it depends on.
const needs = join(dirname(require('node:module').createRequire(join(process.cwd(), 'x.js')).resolve('orivon-bare-wasm/package.json')), 'needs')
const there = new Set([...readdirSync(join(beside, 'packages')), ...readdirSync(needs)])
for (const folder of [...readdirSync(needs).map((one) => join(needs, one)), ...(process.env.NAME === 'orivon-bare-wasm' ? readdirSync(join(beside, 'packages')).map((one) => join(beside, 'packages', one)) : [])]) {
  const lost = Object.keys(require(join(folder, 'package.json')).dependencies ?? {}).filter((one) => !there.has(one.replace(/^@/, '').replace('/', '__')))
  if (lost.length > 0) fail(`${folder} depends on ${lost.join(', ')}, which the package does not have`)
}
const notices = readFileSync(join(beside, 'THIRD-PARTY-NOTICES'), 'utf8')
const missing = listed.linked.filter((one) => !notices.includes(`## add-on ${one}\n`))
if (missing.length > 0) fail(`no notice of ${missing.join(', ')}`)
for (const part of ['bare', 'quickjs', 'libqjs', 'libuv', 'rocksdb', 'boringssl', 'c-ares', 'zlib', 'libsodium', 'libudx', 'hdrhistogram', 'wasix-libc', 'libc++', 'compiler-rt']) {
  if (!notices.includes(`## ${part}\n`)) fail(`no notice of ${part}`)
}
console.log(`installed: ${listed.linked.length} add-ons, sha256 ${listed.sha256.slice(0, 12)}`)
JS
) || fail "the installed package is not whole"
installed=$work/app/node_modules/$name
# The way orivon-sdk finds the plugin: the path package.json names, over an app with one worker.
mkdir -p "$work/pear/workers"; echo "Bare.IPC.write('hi')" > "$work/pear/workers/main.js"
(cd "$work/app" && INSTALLED="$installed" PEAR="$work/pear" node - <<'JS'
const { existsSync, readFileSync } = require('node:fs')
const { join } = require('node:path')
const { pathToFileURL } = require('node:url')
const installed = process.env.INSTALLED
const dir = process.env.PEAR
const manifest = JSON.parse(readFileSync(join(installed, 'package.json'), 'utf8'))
const fail = (why) => { console.log(why); process.exit(1) }
async function main () {
  const plugin = (await import(pathToFileURL(join(installed, manifest.orivon.plugin)))).default
  if (plugin.api !== 1) fail('the plugin is not of api 1')
  // What a pack imports.
  const { createPlugin } = await import(pathToFileURL(require('node:module').createRequire(join(process.cwd(), 'x.js')).resolve('orivon-bare-wasm/plugin')))
  if (typeof createPlugin !== 'function' || createPlugin({ name: 'a-pack' }).api !== 1) fail('orivon-bare-wasm/plugin gives no createPlugin')
  const source = { path: 'workers/main.js', text: readFileSync(join(dir, 'workers/main.js'), 'utf8'), loads: [] }
  const setup = await plugin.setup({ dir, mode: 'build', options: {}, env: {}, address: `/orivon-plugins/${manifest.name}/`, appPath: '/orivon/app',
    scratch: join(dir, '.orivon/plugins', manifest.name), limits: { concurrentSockets: 512, defaultConcurrentSockets: 64 }, sources: () => [source] })
  const built = await setup.build()
  const problems = [...setup.findings, ...built.findings].filter((one) => one.level === 'problem')
  if (problems.length > 0) fail(problems.map((one) => one.what).join('\n'))
  for (const file of ['bare.wasm', 'workers/main.js.bundle', 'THIRD-PARTY-NOTICES']) if (built.files?.[file] === undefined) fail(`the plugin gives no ${file}`)
  if (!existsSync(join(installed, 'LICENSE'))) fail('no LICENSE')
  console.log('plugin: a worker bundled')
}
main().catch((error) => fail(error.stack))
JS
) || fail "the plugin does not load from the installed package"
# The add-ons of a page's own thread, which a pack takes from this package: loaded out of it as a page loads them.
if [ -z "$MORE" ]; then
  [ -d "$installed/page" ] || fail "the package has no add-ons for a page's own thread: page/build.sh and packaging/page.mjs make them"
  PACKAGE=$installed timeout 120 node --no-warnings --experimental-wasm-exnref --test-force-exit "$ROOT/page/tests/package.test.cjs" > "$work/page" 2>&1 || { cat "$work/page"; fail "the add-ons of a page's own thread do not work from the installed package"; }
  echo "page: every add-on works from the installed package"
fi
cat > "$work/run/hello.js" <<'JS'
const path = require('bare-path')
const sodium = require('sodium-native')
const out = Buffer.alloc(32)
sodium.crypto_generichash(out, Buffer.from('package'))
console.log(`hello from ${Bare.platform}-${Bare.arch}`, path.basename(__filename), out.length)
JS
# The two add-ons and what they need are laid out from the program's sources, then the JavaScript of each add-on is replaced by the package's own packages/,
# which is what a site's build takes.
names="bare-path sodium-native"
if [ -n "${PINNED:-}" ]; then
  versions=$(node -p "require('$installed/linked.json').linked.filter((one) => /^(bare-path|sodium-native)@/.test(one)).join(' ')")
  echo '{"name":"run","version":"1.0.0"}' > "$work/run/package.json"
  npm --prefix "$work/run" install --prefer-offline --ignore-scripts --no-audit --no-fund $versions > "$work/lay" 2>&1 || { tail -5 "$work/lay"; fail "npm cannot lay them out"; }
  names=$(cd "$installed/packages" && for one in *; do [ -d "$work/run/node_modules/$one" ] && echo "$one"; done)
else
  node "$ROOT/tests/lay-modules.mjs" "$work/run" bare-path sodium-native > "$work/lay" 2>&1 || { tail -5 "$work/lay"; fail "they cannot be laid out from src/"; }
fi
for name in $names; do rm -rf "$work/run/node_modules/$name" && cp -r "$installed/packages/$name" "$work/run/node_modules/$name"; done
timeout 60 "$ROOT/scripts/run.sh" --dir "$work/run" "$installed/bare.wasm" /hello.js > "$work/out" 2> "$work/err"; code=$?
want="hello from wasix-wasm32 hello.js 32"
[ $code = 0 ] && [ "$(cat "$work/out")" = "$want" ] || { echo "exit code $code; wanted: $want"; cat "$work/out"; tail -30 "$work/err"; fail "the program does not run from the package"; }
cat "$work/out"; echo "package: PASS"
