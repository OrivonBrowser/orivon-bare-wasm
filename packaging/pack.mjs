#!/usr/bin/env node
// pack.mjs [--more <pack>] [--dist <folder>] [--src <folder> | --notices <file>] [--out <folder>] [--version <x.y.z>]: makes the npm package of the program in dist/ and the plugin in plugin/, as a tarball in build/package/.
// --more <pack> makes a pack's package instead (bare/README.md): its folder's dist/, package.json, plugin.js and package.README.md, as a tarball in build/package-<folder's name>/.
// src/ is the source tree the program was built from: the licences are read there. --notices names the notices gathered from it when the program was built, for a program that
// packaging/program.mjs laid out. SHIM, a checkout of orivon-shim, lets the program itself say what is linked
// into it; it is needed where dist/ has no linked.json yet. Nothing is published.
import { execFileSync } from 'node:child_process'
import { createHash } from 'node:crypto'
import { cpSync, existsSync, mkdirSync, readdirSync, readFileSync, realpathSync, rmSync, statSync, writeFileSync } from 'node:fs'
import { basename, join, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'
import { parseArgs } from 'node:util'
import { gatherNotices } from './notices.mjs'

const root = fileURLToPath(new URL('../', import.meta.url))
const { values } = parseArgs({ options: { more: { type: 'string' }, dist: { type: 'string' }, src: { type: 'string' }, notices: { type: 'string' }, out: { type: 'string' }, version: { type: 'string' } } })
const more = values.more === undefined ? undefined : resolve(values.more)
const dist = resolve(values.dist ?? join(more ?? root, 'dist'))
const src = resolve(values.src ?? join(root, 'src'))
const out = resolve(values.out ?? join(root, more === undefined ? 'build/package' : `build/package-${basename(more)}`))
const sha256 = (bytes) => createHash('sha256').update(bytes).digest('hex')
const fail = (why) => { console.error(`pack.mjs: ${why}`); process.exit(1) }

const program = join(dist, 'bare.wasm')
if (!existsSync(program)) fail(`there is no ${program}: scripts/build.sh makes it`)
const wasm = readFileSync(program)

const bare = JSON.parse(readFileSync(join(root, 'deps.json'), 'utf8')).libraries.bare.ref.replace(/^v/, '')
const said = process.env.SHIM === undefined
  ? undefined
  : execFileSync(join(root, 'scripts/run.sh'), [program, '--linked'], { encoding: 'utf8', timeout: 120_000, stdio: ['ignore', 'pipe', 'ignore'] }).split('\n').filter(Boolean)
const listed = join(dist, 'linked.json')
let linked
if (existsSync(listed)) {
  linked = JSON.parse(readFileSync(listed, 'utf8'))
  if (linked.sha256 !== sha256(wasm)) fail(`${listed} is of another program: it says ${linked.sha256}`)
  if (linked.bare !== bare) fail(`${listed} says Bare ${linked.bare} and deps.json ${bare}`)
  if (said !== undefined && said.join() !== linked.linked.join()) fail(`${listed} does not list what the program says is linked in`)
} else {
  if (said === undefined) fail(`${dist} has no linked.json: set SHIM so that the program can say what is linked in`)
  linked = { sha256: sha256(wasm), bare, linked: said }
}

const packages = join(dist, 'packages')
const folders = existsSync(packages) ? readdirSync(packages) : []
const held = folders.map((folder) => `${folder}@${JSON.parse(readFileSync(join(packages, folder, 'package.json'), 'utf8')).version}`)
if ([...held].sort().join() !== [...linked.linked].sort().join()) fail(`${packages} is not what is linked in (node scripts/packages.mjs writes it)`)

const { text, counts } = values.notices === undefined ? gatherNotices({ root, src, wasm, linked: linked.linked, more }) : { text: readFileSync(resolve(values.notices), 'utf8') }
const unnoticed = linked.linked.filter((one) => !text.includes(`## add-on ${one}\n`))
if (unnoticed.length > 0) fail(`the notices have no section for ${unnoticed.join(', ')}`)

const manifest = JSON.parse(readFileSync(more === undefined ? join(root, 'packaging/package.template.json') : join(more, 'package.json'), 'utf8'))
if (values.version !== undefined) manifest.version = values.version
manifest.bare = bare
const staged = join(out, 'package')
rmSync(out, { recursive: true, force: true })
mkdirSync(staged, { recursive: true })
writeFileSync(join(staged, 'package.json'), `${JSON.stringify(manifest, null, 2)}\n`)
writeFileSync(join(staged, 'bare.wasm'), wasm)
writeFileSync(join(staged, 'linked.json'), `${JSON.stringify(linked)}\n`)
cpSync(realpathSync(packages), join(staged, 'packages'), { recursive: true })
cpSync(more === undefined ? join(root, 'packaging/package.README.md') : join(more, 'package.README.md'), join(staged, 'README.md'))
writeFileSync(join(staged, 'THIRD-PARTY-NOTICES'), text)
cpSync(join(root, 'LICENSE'), join(staged, 'LICENSE'))
if (more !== undefined) cpSync(join(more, 'plugin.js'), join(staged, 'plugin.js'))
// plugin/package.json only makes this checkout's Node read ES modules: the package's own manifest says so for all of it.
else cpSync(join(root, 'plugin'), join(staged, 'plugin'), { recursive: true, filter: (from) => from !== join(root, 'plugin/package.json') })

const [packed] = Object.values(JSON.parse(execFileSync('npm', ['pack', '--json', '--ignore-scripts', '--pack-destination', out], { cwd: staged, encoding: 'utf8', maxBuffer: 1 << 26 })))
// npm leaves some names out by itself; what a site's build reads from the package must all be in it.
const inside = new Set(packed.files.map((file) => file.path))
const walk = (folder, at = '') => readdirSync(join(folder, at), { withFileTypes: true }).flatMap((entry) => entry.isDirectory() ? walk(folder, `${at}${entry.name}/`) : [`${at}${entry.name}`])
const lost = walk(staged).filter((path) => !inside.has(path))
if (lost.length > 0) fail(`npm left out of the package: ${lost.join(', ')}`)

const tarball = join(out, packed.filename)
if (counts !== undefined) console.log(`notices: ${counts.libraries} libraries, ${counts.addons} add-ons, ${counts.packages} bundled packages, ${counts.toolchain} toolchain parts, ${counts.texts} distinct licence texts`)
console.log(`bare.wasm  ${sha256(wasm)}  ${wasm.length} bytes`)
console.log(`${tarball}  ${sha256(readFileSync(tarball))}  ${statSync(tarball).size} bytes`)
