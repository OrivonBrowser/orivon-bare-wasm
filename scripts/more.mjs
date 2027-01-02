#!/usr/bin/env node
// more.mjs: a pack (bare/README.md): a folder with addons.json, deps.json and patches/ in the shape of this repository's, whose add-ons are linked into a second
// program beside everything of bare.wasm. BW_MORE names it. Run as a script: check | names | link, all of the pack of BW_MORE.
import { createHash } from 'node:crypto'
import { existsSync, mkdirSync, readdirSync, readFileSync, rmSync, symlinkSync } from 'node:fs'
import { dirname, join, relative, resolve } from 'node:path'
import { fileURLToPath, pathToFileURL } from 'node:url'

const json = (path) => JSON.parse(readFileSync(path, 'utf8'))

/** The hash of a folder's files and their names: the pin of an add-on that a pack carries itself. */
function treeHash (folder) {
  const hash = createHash('sha256')
  for (const entry of readdirSync(folder, { recursive: true, withFileTypes: true }).filter((one) => one.isFile()).map((one) => join(one.parentPath, one.name)).sort()) {
    const text = readFileSync(entry)
    hash.update(`${relative(folder, entry)}\0${text.length}\0`).update(text)
  }
  return hash.digest('hex')
}

/** The pins and add-ons of this repository with those of `more`, a pack's folder, if there is one. */
export function readPack (root, more = process.env.BW_MORE || undefined) {
  const deps = json(join(root, 'deps.json'))
  const base = json(join(root, 'bare/addons.json')).map(({ addon }) => addon)
  if (more === undefined) return { deps, base, added: [], subsets: [], own: new Set(), more: undefined, patches: (name) => join(root, 'patches', name) }
  const folder = resolve(more)
  const pins = json(join(folder, 'deps.json'))
  const added = json(join(folder, 'addons.json')).map(({ addon }) => addon)
  const own = new Set()
  for (const kind of ['libraries', 'addons']) {
    for (const [name, dep] of Object.entries(pins[kind] ?? {})) {
      // A pack adds. What the program holds already is this repository's to pin and to patch.
      if (deps.libraries[name] !== undefined || deps.addons[name] !== undefined) throw new Error(`${folder}/deps.json names ${name}, which deps.json pins already`)
      // `path` names a folder of the pack itself, for an add-on that has no repository of its own.
      deps[kind][name] = dep.path === undefined ? dep : { path: resolve(folder, dep.path), within: dep.path, sha256: treeHash(resolve(folder, dep.path)) }
      own.add(name)
    }
  }
  for (const name of added) {
    if (base.includes(name)) throw new Error(`${folder}/addons.json names ${name}, which is linked in already`)
    if (deps.addons[name] === undefined) throw new Error(`${folder}/deps.json has no add-on ${name}`)
  }
  // addons.<name>.json: a program of the pack with only some of its add-ons, in dist/<name>/.
  const subsets = readdirSync(folder).flatMap((file) => /^addons\.([a-z0-9-]+)\.json$/.exec(file)?.[1] ?? []).sort().map((name) => {
    const held = json(join(folder, `addons.${name}.json`)).map(({ addon }) => addon)
    const stray = held.find((addon) => !added.includes(addon))
    if (stray !== undefined) throw new Error(`${folder}/addons.${name}.json names ${stray}, which addons.json does not add`)
    return { name, added: held }
  })
  return { deps, base, added, subsets, own, more: folder, patches: (name) => join(own.has(name) ? folder : root, 'patches', name) }
}

if (process.argv[1] !== undefined && import.meta.url === pathToFileURL(resolve(process.argv[1])).href) {
  const root = fileURLToPath(new URL('../', import.meta.url))
  const pack = readPack(root)
  const command = process.argv[2]
  if (command === 'subsets') console.log(pack.subsets.map(({ name }) => name).join(' '))
  else if (command === 'names') console.log([...pack.own].join(' '))
  // Where CMake looks for an add-on by its name: the one node_modules of src/.
  else if (command === 'link') {
    for (const name of pack.added) {
      const at = join(root, 'src/node_modules', name)
      rmSync(at, { recursive: true, force: true })
      mkdirSync(dirname(at), { recursive: true })
      symlinkSync(relative(dirname(at), join(root, 'src', name)), at)
    }
  } else if (command === 'check') {
    for (const name of pack.own) {
      const pinned = join(root, 'src', name, '.git/pinned')
      const dep = pack.deps.libraries[name] ?? pack.deps.addons[name]
      // src/ is one folder for every pack: a source that another pin left there is fetched anew.
      if (existsSync(pinned) && readFileSync(pinned, 'utf8').trim() !== (dep.commit ?? dep.sha256)) rmSync(join(root, 'src', name), { recursive: true, force: true })
    }
  } else throw new Error(`more.mjs: no command ${command}`)
}
