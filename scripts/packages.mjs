#!/usr/bin/env node
// packages.mjs: writes dist/linked.json, and dist/packages/<scope__name>/ for each add-on that bare/addons.json links in: what npm publishes of the package, from the very source in src/ that
// was compiled, without its prebuilds, tests, C and build files, and with its licence. A site is built with these, as an add-on answers only the JavaScript of its version.
// With BW_MORE, the same for a pack's program, in its dist/, and its THIRD-PARTY-NOTICES.
import { execFileSync } from 'node:child_process'
import { createHash } from 'node:crypto'
import { cpSync, existsSync, mkdirSync, readFileSync, renameSync, rmSync, writeFileSync } from 'node:fs'
import { dirname, join } from 'node:path'
import { fileURLToPath } from 'node:url'
import { gatherNotices } from '../packaging/notices.mjs'
import { readPack } from './more.mjs'

const root = fileURLToPath(new URL('../', import.meta.url))
const src = join(root, 'src')
const left = /^(prebuilds|tests?|cmake|patches)\/|^test\.[cm]?js$|(^|\/)CMakeLists\.txt$|\.(c|cc|cpp|h|hh|hpp|m|mm|S|in|cmake|gyp|gypi|patch|xcprivacy)$/

const read = (path) => JSON.parse(readFileSync(join(root, path), 'utf8'))

/** dist/packages/ and dist/linked.json of one program, whose folder holds it as bare.wasm. */
function write (dist, addons) {
const out = join(dist, 'packages')
const making = `${out}.new`

// npm knows what it publishes. An add-on's folder in src/ has the name of its package.
const said = JSON.parse(execFileSync('npm', ['pack', ...addons.map((addon) => `./${addon}`), '--dry-run', '--json', '--ignore-scripts'], { cwd: src, encoding: 'utf8', stdio: ['ignore', 'pipe', 'ignore'], maxBuffer: 1 << 26 }))
const packages = new Map((Array.isArray(said) ? said : Object.values(said)).map((entry) => [entry.name, entry]))

rmSync(making, { recursive: true, force: true })
for (const addon of addons) {
  const found = packages.get(addon)
  if (found === undefined) throw new Error(`npm packs nothing named ${addon} from src/${addon}`)
  const files = found.files.map((file) => file.path).filter((path) => !left.test(path))
  if (!files.some((path) => /^licen[cs]e/i.test(path))) throw new Error(`${addon} is published without a licence`)
  // What its licence asks to keep, published or not.
  if (!files.includes('NOTICE') && existsSync(join(src, addon, 'NOTICE'))) files.push('NOTICE')
  for (const path of files) {
    const to = join(making, addon.replace(/^@/, '').replace('/', '__'), path)
    mkdirSync(dirname(to), { recursive: true })
    cpSync(join(src, addon, path), to)
  }
}
rmSync(out, { recursive: true, force: true })
renameSync(making, out)
console.log(`${out}: ${addons.length} packages`)

// What a site is told of the program beside it (INTERFACES.md, C7).
const linked = {
  sha256: createHash('sha256').update(readFileSync(join(dist, 'bare.wasm'))).digest('hex'),
  bare: read('deps.json').libraries.bare.ref.slice(1),
  // A scoped add-on is written scope__name, as the program registers it.
  linked: addons.map((addon) => `${addon.replace(/^@/, '').replace('/', '__')}@${read(`src/${addon}/package.json`).version}`).sort()
}
writeFileSync(join(dist, 'linked.json'), JSON.stringify(linked) + '\n')
return linked.linked
}

const pack = readPack(root)
write(join(root, 'dist'), pack.base)
if (pack.more !== undefined) {
  const dist = join(pack.more, 'dist')
  const linked = write(dist, [...pack.base, ...pack.added])
  const { text } = gatherNotices({ root, src, wasm: readFileSync(join(dist, 'bare.wasm')), linked, more: pack.more })
  writeFileSync(join(dist, 'THIRD-PARTY-NOTICES'), text)
  for (const subset of pack.subsets) {
    const dist = join(pack.more, 'dist', subset.name)
    const linked = write(dist, [...pack.base, ...subset.added])
    const { text } = gatherNotices({ root, src, wasm: readFileSync(join(dist, 'bare.wasm')), linked, more: pack.more, subset: subset.name })
    writeFileSync(join(dist, 'THIRD-PARTY-NOTICES'), text)
  }
}
