#!/usr/bin/env node
// precompile.mjs <src> <build folder> <bare.js.h> <runtime.bundle.h> <the engine's object>: writes precompiled.c, the bytecode of Bare's own JavaScript, which every start and
// every thread would else compile: bare.js, and the scripts of the sidecar runtime's bundle. Never an app's.
//
// The bytecode is made by the engine in src/quickjs, compiled here for this computer (HOST_CC, else cc); it does not depend on the size of a pointer. It stops the build when the
// engine in the program numbers its operations otherwise. In the program each is taken only for the very text it was made of, and else that text is compiled.
import { execFileSync, spawnSync } from 'node:child_process'
import { createHash } from 'node:crypto'
import { existsSync, mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs'
import { createRequire } from 'node:module'
import { dirname, join } from 'node:path'
import { fileURLToPath } from 'node:url'

const here = dirname(fileURLToPath(import.meta.url))
const [src, out, bareHeader, bundleHeader, engineObject] = process.argv.slice(2)
const engine = join(src, 'quickjs')
const shared = join(src, 'libqjs/src')
const cc = process.env.HOST_CC ?? 'cc'
const fail = (why) => { console.error(`precompile: ${why}`); process.exit(1) }

/** The bytes of the one array of a header that a bundler wrote. */
function bytesOf (header) {
  const text = readFileSync(header, 'utf8')
  const start = text.indexOf('{', text.indexOf('['))
  return Buffer.from(text.slice(start + 1, text.indexOf('}', start)).split(',').map((byte) => byte.trim()).filter(Boolean).map(Number))
}

// The compiler: one for each state of the engine's sources and of this folder.
const sources = [...readdirSync(engine).filter((file) => /\.[ch]$|^VERSION$/.test(file)).sort().map((file) => join(engine, file)), join(shared, 'precompiled.h'), join(here, 'precompile.c')]
const hash = createHash('sha256').update(cc)
for (const source of sources) hash.update(source).update(readFileSync(source))
const work = join(out, 'precompile')
const tool = join(work, `precompile-${hash.digest('hex').slice(0, 16)}`)
if (!existsSync(tool)) {
  rmSync(work, { recursive: true, force: true })
  mkdirSync(work, { recursive: true })
  const made = spawnSync(cc, ['-O1', '-w', '-D_GNU_SOURCE', `-DCONFIG_VERSION="${readFileSync(join(engine, 'VERSION'), 'utf8').trim()}"`, `-I${engine}`, `-I${shared}`, join(here, 'precompile.c'),
    ...['quickjs', 'dtoa', 'libregexp', 'libunicode', 'cutils'].map((name) => join(engine, `${name}.c`)), '-lm', '-lpthread', '-o', tool], { encoding: 'utf8' })
  if (made.error) fail(`${cc} does not run (${made.error.code}): it compiles the engine for this computer. HOST_CC names another C compiler.`)
  if (made.status !== 0) fail(`${cc} does not compile the engine:\n${made.stderr}`)
}

// What Bare compiles at a start, under the names it uses.
const Bundle = createRequire(join(src, '.bundler/package.json'))('bare-bundle')
const bundle = Bundle.from(bytesOf(bundleHeader))
const scripts = [{ name: 'bare:/bare.js', bytes: bytesOf(bareHeader), args: 'bare,require' }]
for (const key of bundle.keys()) {
  if (/\.c?js$/.test(key)) scripts.push({ name: new URL(`bare:/sidecar.bundle${key}`).href, bytes: bundle.read(key), args: 'require,module,exports,__filename,__dirname' })
}
const folder = join(work, 'scripts')
rmSync(folder, { recursive: true, force: true })
mkdirSync(folder)
const list = scripts.map(({ name, bytes, args }, i) => { writeFileSync(join(folder, `${i}.js`), bytes); return `${name}\t${join(folder, `${i}.js`)}\t${args}\n` }).join('')
writeFileSync(join(work, 'scripts.list'), list)
const bin = join(work, 'precompiled.bin')
const said = execFileSync(tool, [bin], { input: list, encoding: 'utf8', maxBuffer: 1 << 26 }).trimEnd().split('\n').map((line) => line.split(/ (.*)/s))
const made = said.filter(([what]) => what === 'made').map(([, rest]) => rest.split('\t'))
const left = said.filter(([what]) => what === 'left').map(([, rest]) => rest.replace('\t', ': '))
if (made[0]?.[0] !== 'bare:/bare.js') fail(`bare.js did not compile: ${left[0]}`)

// The bytecode ends with what its numbers depend on, and the engine in the program holds the same.
const bytecode = readFileSync(bin)
const format = bytecode.subarray(bytecode.length - 16)
if (!readFileSync(engineObject).includes(format)) fail(`the bytecode is not of the engine in the program (${engineObject}): it numbers its operations or names otherwise`)

writeFileSync(join(out, 'precompiled.c'), `// Written by bare/precompile/precompile.mjs from ${scripts.length} scripts.
#include "precompiled.h"

static const uint8_t bytes[] = {
#embed "precompile/precompiled.bin"
};

const js_precompiled_function_t js_precompiled_functions[] = {
${made.map(([name, hash, at, len]) => `  {${JSON.stringify(name)}, 0x${hash}ull, bytes + ${at}, ${len}},`).join('\n')}
  {0},
};
`)
console.log(`precompiled ${made.length} scripts of Bare's own: ${bytecode.length} bytes${left.length > 0 ? `; compiled when used: ${left.join(', ')}` : ''}`)
