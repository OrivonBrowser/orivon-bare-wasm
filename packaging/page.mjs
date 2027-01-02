#!/usr/bin/env node
// page.mjs [<folder>]: lays out what the npm package holds for the page's own thread, as <folder> (build/page-package): the programs page/build.sh made,
// each package's own JavaScript at the same version with a binding.js over its program, and the licences of what is in them, the ones a source states for
// itself among them (notices.mjs).
import { execFileSync } from 'node:child_process'
import { cpSync, existsSync, mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs'
import { join, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'
import { bundleOf } from '../plugin/bundle.js'
import { findProgram } from '../plugin/program.js'
import { gatherFolder } from './notices.mjs'

const root = fileURLToPath(new URL('../', import.meta.url))
const out = resolve(process.argv[2] ?? join(root, 'build/page-package'))
const src = (name) => join(root, 'page/src', name)
/** Where the program's own sources are (`scripts/fetch.mjs`). */
const programSrc = (name) => join(root, 'src', name)
const fail = (why) => { console.error(`page.mjs: ${why}`); process.exit(1) }

/** What of each package is its JavaScript, and the sources compiled into its program. */
const ADDONS = {
  'crc-native': { files: ['index.js'], sources: ['crc-native', 'libcrc'] },
  'quickbit-native': { files: ['index.js'], sources: ['quickbit-native', 'libquickbit', 'libsimdle', 'libjstl-udx-quickbit'] },
  'rabin-native': { files: ['index.js'], sources: ['rabin-native', 'librabin'] },
  'simdle-native': { files: ['index.js'], sources: ['simdle-native', 'libsimdle', 'libjstl-sodium-simdle'] },
  'sodium-native': { files: ['index.js'], sources: ['sodium-native', 'libsodium', 'libjstl-sodium-simdle'] },
  'udx-native': { files: ['lib'], sources: ['udx-native', 'libudx', 'libjstl-udx-quickbit'] }
}
/** What every program holds, whose texts are beside this file, and the headers that became part of it. */
const TOOLCHAIN = { 'wasi-libc, the C library': 'wasi-libc.txt', 'libuv, whose interface page/uv has': 'libuv.txt', 'libc++': 'llvm-libcxx.txt', 'libc++abi': 'llvm-libcxxabi.txt', libunwind: 'llvm-libunwind.txt', 'compiler-rt': 'llvm-compiler-rt.txt' }
const HEADERS = ['emnapi', 'bare-compat-napi']
/** The packages whose add-on is one of the program's: their JavaScript, over a binding that reaches it. */
const STORAGE = { 'rocksdb-native': { files: ['index.js', 'lib'], make: 'rocksdb' }, 'fs-native-extensions': { files: ['index.js'], make: 'fsExtensions' } }

const bindingText = (name) => `// The add-on of ${name} for a page's own thread, in place of a prebuild.
const { place, load } = require('../../plugin/runtime/page/load.cjs')
const { bindingOf } = require('../../plugin/runtime/page/${name}.cjs')

${name === 'udx-native' ? "// A connection has to be kept up while the tab is hidden.\nrequire('../../plugin/runtime/page/clock.cjs').keepTime(globalThis, `${place.address}page-clock.js`)\n" : ''}module.exports = bindingOf(load('${name}'), place.ports === undefined ? {} : { ports: place.ports })
`

const json = (path) => JSON.parse(readFileSync(join(root, path), 'utf8'))
const deps = json('page/deps.json')
const programDeps = json('deps.json')
const { leftOut } = json('packaging/parts.json')
const notices = ['# What the programs for a page\'s own thread hold\n\nEach part keeps its own licence. The texts are as their authors wrote them.\n']
const problems = []
const notice = (title, texts) => notices.push(`## ${title}\n\n${texts.map((text) => text.trim()).join('\n\n')}\n`)
const gathered = (title, name, folder) => {
  const part = gatherFolder(name, folder, leftOut[name], false, problems)
  if (part === undefined) return
  notice(title, [
    ...[...part.texts, ...part.notices].map((one) => one.text),
    ...part.comments.map((group) => `In its sources:\n${[...group.owners].sort().map((owner) => `  ${owner}`).join('\n')}${group.terms === '' ? '' : `\n\n${group.terms}`}`)
  ])
}

/** The sources whose licence was said: two programs may hold one. */
const said = new Set()
rmSync(out, { recursive: true, force: true })
for (const [name, { files, make }] of Object.entries(STORAGE)) {
  const fields = JSON.parse(readFileSync(join(programSrc(name), 'package.json'), 'utf8'))
  if (`v${fields.version}` !== programDeps.addons[name].ref) fail(`src/${name} is ${fields.version} and deps.json says ${programDeps.addons[name].ref}`)
  const folder = join(out, name)
  mkdirSync(folder, { recursive: true })
  for (const file of files) cpSync(join(programSrc(name), file), join(folder, file), { recursive: true })
  const { version, description, license, main, imports } = fields
  writeFileSync(join(folder, 'package.json'), `${JSON.stringify({ name, version, description, license, main, imports }, null, 2)}\n`)
  writeFileSync(join(folder, 'binding.js'), `// The add-on of ${name} for a page: it is the program's, which the page's calls reach.\nmodule.exports = require('../../plugin/runtime/page/storage/page.cjs').${make}()\n`)
}
// The script that program runs, with the add-ons as it holds them. page/storage/lay.sh lays it out as build/storage/.
{
  const dist = join(root, 'dist')
  const found = findProgram({}, join(dist, 'bare.wasm'))
  if (found.program === undefined) fail(`there is no program to bundle the storage script for: ${found.findings.map((one) => one.what).join(', ')}`)
  execFileSync('bash', [join(root, 'page/storage/lay.sh')], { stdio: 'ignore' })
  const staged = join(root, 'build/storage')
  const made = await bundleOf(staged, 'page/storage/helper.js', found.program)
  if (made.bytes === undefined) fail(`the storage script cannot be bundled: ${made.findings.map((one) => `${one.file} ${one.what}`).join(', ')}`)
  mkdirSync(out, { recursive: true })
  writeFileSync(join(out, 'storage.bundle'), made.bytes)
}
for (const [name, { files, sources }] of Object.entries(ADDONS)) {
  const program = join(root, 'build/page', `${name}.node.wasm`)
  if (!existsSync(program)) fail(`there is no ${program}: page/build.sh makes it`)
  const fields = JSON.parse(readFileSync(join(src(name), 'package.json'), 'utf8'))
  if (`v${fields.version}` !== deps.addons[name].ref) fail(`page/src/${name} is ${fields.version} and page/deps.json says ${deps.addons[name].ref}`)
  const folder = join(out, name)
  mkdirSync(folder, { recursive: true })
  for (const file of files) cpSync(join(src(name), file), join(folder, file), { recursive: true })
  const { version, description, license, main, imports } = fields
  writeFileSync(join(folder, 'package.json'), `${JSON.stringify({ name, version, description, license, main, imports: imports?.['#binding'] === undefined ? imports : { ...imports, '#binding': './binding.js' } }, null, 2)}\n`)
  writeFileSync(join(folder, 'binding.js'), bindingText(name))
  cpSync(program, join(out, `${name}.node.wasm`))
  for (const source of sources) {
    if (said.has(source)) continue
    said.add(source)
    const pinned = deps.addons[source] ?? deps.libraries[source]
    gathered(`${source} ${pinned.ref} (https://github.com/${pinned.repo})`, source, src(source))
  }
}
for (const name of Object.keys(STORAGE)) gathered(`${name} ${programDeps.addons[name].ref} (https://github.com/${programDeps.addons[name].repo})`, name, programSrc(name))
for (const name of HEADERS) gathered(`${name} (npm)`, name, join(root, 'page/node_modules', name))
for (const [title, file] of Object.entries(TOOLCHAIN)) notice(title, [readFileSync(join(root, 'packaging/texts', file), 'utf8')])
if (problems.length > 0) fail(`the notices cannot be made:\n  ${problems.join('\n  ')}`)
writeFileSync(join(out, 'THIRD-PARTY-NOTICES'), notices.join('\n'))
console.log(out)
