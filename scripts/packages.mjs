#!/usr/bin/env node
// packages.mjs: writes dist/linked.json, and dist/packages/<scope__name>/ for each add-on that bare/addons.json links in: what npm publishes of the package, from the very source in src/ that
// was compiled, without its prebuilds, tests, C and build files, and with its licence. A site is built with these, as an add-on answers only the JavaScript of its version.
import { execFileSync } from 'node:child_process'
import { createHash } from 'node:crypto'
import { cpSync, existsSync, mkdirSync, readFileSync, renameSync, rmSync, writeFileSync } from 'node:fs'
import { dirname, join } from 'node:path'
import { fileURLToPath } from 'node:url'

const root = fileURLToPath(new URL('../', import.meta.url))
const src = join(root, 'src')
const out = join(root, 'dist/packages')
const making = `${out}.new`
const addons = JSON.parse(readFileSync(join(root, 'bare/addons.json'), 'utf8')).map(({ addon }) => addon)
const left = /^(prebuilds|tests?|cmake|patches)\/|^test\.[cm]?js$|(^|\/)CMakeLists\.txt$|\.(c|cc|cpp|h|hh|hpp|m|mm|S|in|cmake|gyp|gypi|patch|xcprivacy)$/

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
console.log(`dist/packages: ${addons.length} packages`)

// What a site is told of the program beside it (INTERFACES.md, C7).
const read = (path) => JSON.parse(readFileSync(join(root, path), 'utf8'))
writeFileSync(join(root, 'dist/linked.json'), JSON.stringify({
  sha256: createHash('sha256').update(readFileSync(join(root, 'dist/bare.wasm'))).digest('hex'),
  bare: read('deps.json').libraries.bare.ref.slice(1),
  linked: addons.map((addon) => `${addon}@${read(`src/${addon}/package.json`).version}`).sort()
}) + '\n')
