#!/usr/bin/env node
// media.mjs [--out <folder>] [--release <tag>] [--check]: packs the two programs of packs/media/dist/ that a build fetches for pictures, sound and video (plugin/media.js), each
// a file of its own for the release page: bare-pictures.tar.gz (dist/pictures/) and bare-media.tar.gz (dist/). Each holds bare.wasm, linked.json, packages/, needs/
// and the licences. With --release it writes their pins into packaging/program.json, for the release of that tag. Nothing is published.
import { execFileSync } from 'node:child_process'
import { createHash } from 'node:crypto'
import { cpSync, mkdirSync, readFileSync, renameSync, rmSync, statSync, writeFileSync } from 'node:fs'
import { join, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'
import { parseArgs } from 'node:util'
import { readPack } from '../scripts/more.mjs'

const root = fileURLToPath(new URL('../', import.meta.url))
const { values } = parseArgs({ options: { out: { type: 'string' }, release: { type: 'string' }, check: { type: 'boolean', default: false } } })
// --check: every pinned file is where the package will look for it, with the pinned bytes. A release runs it before the package is published.
if (values.check) {
  const { media = [] } = JSON.parse(readFileSync(new URL('program.json', import.meta.url), 'utf8'))
  if (media.length === 0) throw new Error('packaging/program.json pins no program for pictures, sound and video')
  for (const { url, sha256: pinned } of media) {
    const answer = await fetch(url)
    if (!answer.ok) throw new Error(`${url} answered ${answer.status}: attach the file to the release before publishing it`)
    const got = createHash('sha256').update(Buffer.from(await answer.arrayBuffer())).digest('hex')
    if (got !== pinned) throw new Error(`${url} is ${got}, and packaging/program.json pins ${pinned}`)
    console.log(`${url}  ${got}`)
  }
  process.exit(0)
}
const out = resolve(values.out ?? join(root, 'build/media'))
const pack = readPack(root, join(root, 'packs/media'))
const sha256 = (bytes) => createHash('sha256').update(bytes).digest('hex')
const json = (path) => JSON.parse(readFileSync(path, 'utf8'))

// The smaller first: the plugin takes the first that holds what an app asks for.
const programs = [
  { name: 'bare-pictures', dist: join(pack.more, 'dist/pictures'), added: pack.subsets.find((one) => one.name === 'pictures').added },
  { name: 'bare-media', dist: join(pack.more, 'dist'), added: pack.added }
]
const pins = []
for (const { name, dist, added } of programs) {
  const staged = join(out, name)
  rmSync(staged, { recursive: true, force: true })
  mkdirSync(staged, { recursive: true })
  const wasm = readFileSync(join(dist, 'bare.wasm'))
  const linked = json(join(dist, 'linked.json'))
  if (linked.sha256 !== sha256(wasm)) throw new Error(`${dist}/linked.json is of another program`)
  for (const part of ['bare.wasm', 'linked.json', 'packages']) cpSync(join(dist, part), join(staged, part), { recursive: true })
  const { version } = json(join(root, 'packaging/package.template.json'))
  const needs = join(out, `${name}.needs`)
  execFileSync('node', [join(root, 'packaging/needs.mjs'), '--packages', join(dist, 'packages'), '--out', needs], { stdio: 'inherit' })
  cpSync(needs, join(staged, 'needs'), { recursive: true, filter: (from) => from !== join(needs, 'THIRD-PARTY-NOTICES') })
  const source = `Source of this program and of how it is built: https://github.com/OrivonBrowser/orivon-bare-wasm at the tag ${values.release ?? `v${version}`}.\nTo change a part under the LGPL and build it again: packs/media/README.md there.\n`
  writeFileSync(join(staged, 'THIRD-PARTY-NOTICES'), `${source}\n${readFileSync(join(dist, 'THIRD-PARTY-NOTICES'), 'utf8').trimEnd()}\n\n${readFileSync(join(needs, 'THIRD-PARTY-NOTICES'), 'utf8')}`)
  rmSync(needs, { recursive: true, force: true })
  writeFileSync(join(staged, 'package.json'), `${JSON.stringify({ name, version, private: true }, null, 2)}\n`)
  const [packed] = Object.values(JSON.parse(execFileSync('npm', ['pack', '--json', '--ignore-scripts', '--pack-destination', out], { cwd: staged, encoding: 'utf8', maxBuffer: 1 << 26 })))
  const file = `${name}.tar.gz`
  renameSync(join(out, packed.filename), join(out, file))
  const digest = sha256(readFileSync(join(out, file)))
  const addons = added.map((addon) => linked.linked.find((one) => one.startsWith(`${addon}@`))?.split('@')[0])
  pins.push({ file, url: `https://github.com/OrivonBrowser/orivon-bare-wasm/releases/download/${values.release ?? `v${version}`}/${file}`, sha256: digest, addons })
  console.log(`${file}  ${digest}  ${statSync(join(out, file)).size} bytes; bare.wasm ${linked.sha256}  ${wasm.length} bytes`)
}
if (values.release !== undefined) {
  const path = join(root, 'packaging/program.json')
  writeFileSync(path, `${JSON.stringify({ ...json(path), media: pins }, null, 2)}\n`)
} else writeFileSync(join(out, 'media.json'), `${JSON.stringify(pins, null, 2)}\n`)
