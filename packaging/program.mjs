#!/usr/bin/env node
// program.mjs [--out <folder>] [--release]: lays the built program a release ships into build/program/, as dist/ holds it (bare.wasm, linked.json, packages/), with the notices
// gathered when it was built. packaging/program.json pins it: a tarball pack.mjs made from a clean build and the tests of RELEASE.md passed on, by its hash. With --release it
// stops where the sources of the program are not the ones it was built from, which needs the repository's history.
import { execFileSync, spawnSync } from 'node:child_process'
import { createHash } from 'node:crypto'
import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs'
import { join, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'
import { parseArgs } from 'node:util'

const root = fileURLToPath(new URL('../', import.meta.url))
const { values } = parseArgs({ options: { out: { type: 'string' }, release: { type: 'boolean', default: false } } })
const out = resolve(values.out ?? join(root, 'build/program'))
const fail = (why) => { console.error(`program.mjs: ${why}`); process.exit(1) }
const pin = JSON.parse(readFileSync(join(root, 'packaging/program.json'), 'utf8'))

/** What the bytes of the program come from. */
const SOURCES = ['deps.json', 'patches', 'bare', 'libc/patches', 'libc/orivon', 'libc/cxx', 'libc/build.sh', 'libc/cxx.sh', 'libc/patch.sh',
  'scripts/build.sh', 'scripts/toolchain.sh', 'scripts/wasixcc', 'scripts/wasm-ld']
const git = (...args) => spawnSync('git', ['-C', root, ...args], { encoding: 'utf8' })
if (git('cat-file', '-e', `${pin.sources}^{commit}`).status !== 0) {
  if (values.release) fail(`the commit ${pin.sources} of the program's sources is not in this checkout: a release needs the whole history`)
} else {
  const changed = git('diff', '--name-only', pin.sources, 'HEAD', '--', ...SOURCES).stdout.split('\n').filter(Boolean)
  if (changed.length > 0) {
    const said = `the program was built from ${pin.sources.slice(0, 10)}, and its sources changed since: ${changed.slice(0, 5).join(', ')}${changed.length > 5 ? ` and ${changed.length - 5} more` : ''}`
    if (values.release) fail(`${said}. Build it anew and pin it in packaging/program.json (packaging/RELEASE.md)`)
    console.log(`note: ${said}. A release stops here.`)
  }
}

const answer = await fetch(pin.tarball)
if (!answer.ok) fail(`${pin.tarball} answered ${answer.status}`)
const bytes = Buffer.from(await answer.arrayBuffer())
const integrity = `sha512-${createHash('sha512').update(bytes).digest('base64')}`
if (integrity !== pin.integrity) fail(`${pin.tarball} is not the pinned one: it is ${integrity}`)
rmSync(out, { recursive: true, force: true })
mkdirSync(out, { recursive: true })
writeFileSync(join(out, 'pinned.tgz'), bytes)
execFileSync('tar', ['-xzf', 'pinned.tgz', '--strip-components=1', 'package/bare.wasm', 'package/linked.json', 'package/packages', 'package/THIRD-PARTY-NOTICES'], { cwd: out })
rmSync(join(out, 'pinned.tgz'))
for (const part of ['bare.wasm', 'linked.json', 'packages', 'THIRD-PARTY-NOTICES']) if (!existsSync(join(out, part))) fail(`the pinned tarball has no ${part}`)
const sha256 = createHash('sha256').update(readFileSync(join(out, 'bare.wasm'))).digest('hex')
if (sha256 !== pin.sha256) fail(`bare.wasm of the pinned tarball is ${sha256}, and packaging/program.json says ${pin.sha256}`)
console.log(`bare.wasm  ${sha256}  in ${out}`)
