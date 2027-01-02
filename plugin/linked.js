// @ts-check
// An add-on's JavaScript and the binding linked into `bare.wasm` only fit at the same version. A package installed at that or another
// version of the same major, or of an older one that `majors.js` names, is read, for every importer, from the `packages/<scope__name>/` folder that
// stands beside the program: its published files at the linked version. Its path stays the installed one, so its dependencies still come from the app's
// `node_modules`, the nested ones included. What the linked version needs and the app has in no version that fits is placed there as npm would place it,
// from `packages/`, or from `needs/` where it is no add-on.
import { existsSync, readFileSync, realpathSync } from 'node:fs'
import { dirname, join, sep } from 'node:path'
import { fileURLToPath, pathToFileURL } from 'node:url'
import disk from 'bare-pack/fs'
import semver from 'bare-semver'
import { isFields } from './findings.js'
import { adapterFor, answersFor } from './majors.js'

const { readModule, listPrefix, resolveModule } = disk

/** The name a program registers an add-on under: `@scope/name` is `scope__name`. */
export const addonName = (name) => name.replace(/\//g, '__').replace(/^@/, '')

/** The versions of the add-on `name` (as `addonName` writes it) that `linked`, a list of `name@version`, holds. */
export const linkedVersions = (linked, name) => linked.filter((one) => one.startsWith(`${name}@`)).map((one) => one.slice(name.length + 1))

/** The fields of the package.json in `dir`; none where there is no such file. */
export function packageFields (dir) {
  try {
    const manifest = JSON.parse(readFileSync(join(dir, 'package.json'), 'utf8'))
    return isFields(manifest) ? manifest : {}
  } catch {
    return {}
  }
}

/** Whether `version` is one of `range`. A range that is no version range, as a git address, says nothing, so any is. */
function fits (version, range) {
  try {
    return range === '' || range === '*' || semver.satisfies(version, range)
  } catch {
    return true
  }
}

/** The range the package.json in `dir` asks of the dependency `name`, when `version` is outside it. A range that is no version range says nothing. */
export function rangeRefusing (dir, name, version) {
  const fields = packageFields(dir)
  for (const key of ['dependencies', 'optionalDependencies', 'peerDependencies']) {
    const listed = fields[key]
    const range = isFields(listed) ? listed[name] : undefined
    if (typeof range === 'string' && !fits(version, range)) return range
  }
  return undefined
}

/** The folder of the installed package a path is a file of, and the path from it; a nested `node_modules` is another package's. */
function installedAt (path) {
  const parts = path.split(sep)
  const at = parts.lastIndexOf('node_modules')
  if (at === -1) return undefined
  const end = at + (parts[at + 1]?.startsWith('@') === true ? 3 : 2)
  return parts.length < end ? undefined : { dir: parts.slice(0, end).join(sep), rest: parts.slice(end).join(sep) }
}

/**
 * How `bare-pack` reads the files of a bundle over `program` (`program.js`). `replaced` lists, by installed folder, the packages it took from `packages/`,
 * and `placed` the ones it added beside them. `links` are the links of `modules`, the project's `node_modules`, that its own install script makes, by name:
 * npm runs that script for a plain `npm install` alone and takes the links out when it adds a package, so they are followed here whether they are there or not.
 * @param {{ linked: string[], packages: string, needs?: string }} program
 */
export function linkedSources ({ linked, packages, needs }, modules = '', links = {}) {
  const replaced = new Map()
  /** By folder, one that need not exist, the folder of `packages/` or `needs/` that is read for it. */
  const placed = new Map()
  /** How many packages of the app's own were taken over by a newer one: a bundle under way may have read the older. */
  const renewed = { count: 0 }
  const sources = new Map()
  /** By folder, the module that stands where the package's index.js is, the linked version's own beside it as linked-index.js. */
  const adapters = new Map()

  /** The written path of `modules` and its real one, which a file is named by once it was resolved. */
  const roots = Object.keys(links).length === 0 || !existsSync(modules) ? [] : [...new Set([modules, realpathSync(modules)])]

  /** `url`, through the link of `links` it leads into. */
  function followed (url) {
    if (url.protocol !== 'file:') return url
    const path = fileURLToPath(url)
    const root = roots.find((one) => path.startsWith(one + sep))
    if (root === undefined) return url
    const [name, ...rest] = path.slice(root.length + 1).split(sep)
    const target = Object.hasOwn(links, name) ? join(root, links[name]) : undefined
    return target !== undefined && existsSync(target) ? pathToFileURL([target, ...rest].join(sep)) : url
  }

  /** The folder of `packages` that stands for the package installed in `dir`, when one must and can. */
  function standsFor (dir) {
    const { name, version } = packageFields(dir)
    if (typeof name !== 'string' || typeof version !== 'string') return undefined
    const held = linkedVersions(linked, addonName(name))
    const from = join(packages, addonName(name))
    const found = packageFields(from).version
    if (typeof found !== 'string' || !held.includes(found)) return undefined
    // The linked version itself is read from there too: a patch may have taught its JavaScript where it runs.
    return version === found || (!held.includes(version) && answersFor(name, version, found)) ? { from, name, version, found } : undefined
  }

  function sourceOf (dir) {
    if (placed.has(dir)) return placed.get(dir)
    if (sources.has(dir)) return sources.get(dir)
    const stands = standsFor(dir)
    sources.set(dir, stands?.from)
    if (stands !== undefined) {
      if (stands.version !== stands.found) {
        replaced.set(dir, { name: stands.name, installed: stands.version, linked: stands.found })
        const adapter = adapterFor(stands.name, stands.version, stands.found)
        if (adapter !== undefined) adapters.set(dir, adapter)
        provide(dir, stands.from)
      }
    }
    return stands?.from
  }

  /** The package `name` that a file of the one in `dir` gets, its folder and its version, or undefined where there is none. */
  function seenFrom (dir, name) {
    for (let at = dir; ; at = dirname(at)) {
      const folder = join(at, 'node_modules', name)
      if (placed.has(folder)) return { folder, version: packageFields(placed.get(folder)).version }
      const { version } = packageFields(folder)
      if (version !== undefined) return { folder, version: standsFor(folder)?.found ?? version }
      if (dirname(at) === at) return undefined
    }
  }

  /** Places what the package read from `from` for the folder `dir` depends on and does not find there, and what that needs in turn. */
  function provide (dir, from) {
    const { dependencies, optionalDependencies } = packageFields(from)
    for (const [name, range] of Object.entries({ ...(isFields(dependencies) ? dependencies : {}), ...(isFields(optionalDependencies) ? optionalDependencies : {}) })) {
      const seen = seenFrom(dir, name)
      if (seen !== undefined && fits(seen.version, String(range))) continue
      const source = [packages, needs].filter((folder) => folder !== undefined).map((folder) => join(folder, addonName(name))).find((folder) => existsSync(join(folder, 'package.json')))
      if (source === undefined) continue
      // One copy for whoever needs it, as npm does, since packages hand each other objects of it: in the topmost folder where nothing has the name, or in
      // place of an older one that it follows. Only where the app's is another major has the linked package one of its own.
      const top = dir.slice(0, dir.indexOf(`${sep}node_modules${sep}`))
      const follows = seen !== undefined && fits(packageFields(source).version, `^${seen.version}`)
      const to = follows ? seen.folder : join(seen === undefined ? top : dir, 'node_modules', name)
      if (follows) renewed.count += 1
      placed.set(to, source)
      provide(to, source)
    }
  }

  /** Where the bytes of `url` are, when a package of `packages` or `needs` stands for the one it is in. */
  function standIn (url) {
    if (url.protocol !== 'file:') return undefined
    const found = installedAt(fileURLToPath(url))
    const source = found === undefined ? undefined : sourceOf(found.dir)
    if (found === undefined || source === undefined) return undefined
    const adapter = adapters.get(found.dir)
    if (adapter !== undefined && found.rest === 'index.js') return pathToFileURL(adapter)
    if (adapter !== undefined && found.rest === 'linked-index.js') return pathToFileURL(join(source, 'index.js'))
    return pathToFileURL(join(source, found.rest) + (url.pathname.endsWith('/') ? sep : ''))
  }

  return {
    replaced,
    placed,
    renewed,
    /** The fields of the package.json in `dir`, a placed package's too. */
    fieldsOf: (dir) => packageFields(placed.get(dir) ?? dir),
    readModule: async (url) => {
      const at = followed(url)
      return await readModule(standIn(at) ?? at)
    },
    listPrefix: async function * (asked) {
      const url = followed(asked)
      const other = standIn(url)
      if (other === undefined) {
        yield * listPrefix(url)
        return
      }
      const from = other.href.endsWith('/') ? other.href : `${other.href}/`
      const to = url.href.endsWith('/') ? url.href : `${url.href}/`
      for await (const one of listPrefix(other)) yield new URL(one.href.startsWith(from) ? `${to}${one.href.slice(from.length)}` : url.href)
    },
    // A file that only `packages/` or `needs/` holds has no real path of its own: it takes the one of the folder it stands in.
    resolveModule: async (asked) => {
      const url = followed(asked)
      if (standIn(url) === undefined) return await resolveModule(url)
      const found = installedAt(fileURLToPath(url))
      if (placed.has(found.dir)) return url
      return pathToFileURL(join(realpathSync(found.dir), found.rest) + (url.pathname.endsWith('/') ? sep : ''))
    }
  }
}
