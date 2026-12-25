#!/usr/bin/env node
// pin-linked.mjs <folder> [<package>@<version>]...: makes <folder>/package.json, or changes the one there, so that `npm install` puts every add-on that is linked into the
// program at the linked version, wherever something depends on it: another version does not answer. The packages named are added as dependencies; `<add-on>@linked` is the
// linked version. Says `changed` when an install is due, else `same`.
// pin-linked.mjs --check <folder>: fails, with each one, when an add-on in <folder>/node_modules is of another version than the linked one.
import { existsSync, readdirSync, readFileSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'
import { fileURLToPath } from 'node:url'

const root = fileURLToPath(new URL('../', import.meta.url))
const read = (path) => JSON.parse(readFileSync(path, 'utf8'))
const linked = new Map(read(join(root, 'bare/addons.json')).map(({ addon }) => [addon, read(join(root, 'src', addon, 'package.json')).version]))

function * packages (modules) {
  if (!existsSync(modules)) return
  for (const name of readdirSync(modules)) {
    if (name.startsWith('.')) continue
    const folders = name.startsWith('@') ? readdirSync(join(modules, name)).map((inner) => `${name}/${inner}`) : [name]
    for (const folder of folders) {
      const at = join(modules, folder)
      if (existsSync(join(at, 'package.json'))) yield [folder, at]
      yield * packages(join(at, 'node_modules'))
    }
  }
}

const args = process.argv.slice(2)
if (args[0] === '--check') {
  let wrong = 0
  for (const [name, at] of packages(join(args[1], 'node_modules'))) {
    const { version } = read(join(at, 'package.json'))
    if (linked.has(name) && linked.get(name) !== version) { wrong++; console.error(`${name}@${version} in ${at}, and ${linked.get(name)} is linked in`) }
  }
  process.exit(wrong === 0 ? 0 : 1)
}

const [folder, ...wanted] = args
const file = join(folder, 'package.json')
const before = existsSync(file) ? readFileSync(file, 'utf8') : ''
const manifest = before === '' ? { private: true } : JSON.parse(before)
if (wanted.length > 0) manifest.dependencies = {}
for (const spec of wanted) {
  const at = spec.lastIndexOf('@')
  const [name, version] = at > 0 ? [spec.slice(0, at), spec.slice(at + 1)] : [spec, '*']
  if (version === 'linked' && !linked.has(name)) throw new Error(`${name} is not linked in`)
  manifest.dependencies[name] = version === 'linked' ? linked.get(name) : version
}
// What builds a package or judges its style has no part in its tests.
for (const tool of ['cmake-bare', 'cmake-fetch', 'cmake-napi', 'lunte', 'prettier', 'prettier-config-holepunch']) delete manifest.devDependencies?.[tool]
// npm refuses an override of what the package depends on itself, unless both say the same.
for (const kind of ['dependencies', 'devDependencies', 'optionalDependencies', 'peerDependencies']) {
  for (const name of Object.keys(manifest[kind] ?? {})) if (linked.has(name)) manifest[kind][name] = linked.get(name)
}
manifest.overrides = { ...manifest.overrides, ...Object.fromEntries(linked) }
const after = JSON.stringify(manifest, null, 2) + '\n'
if (after !== before) writeFileSync(file, after)
console.log(after === before ? 'same' : 'changed')
