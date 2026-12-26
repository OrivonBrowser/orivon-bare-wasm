// @ts-check
// An add-on's JavaScript and the binding linked into `bare.wasm` only fit at the same version. A package installed at another
// version of the same major is read, for every importer, from the `packages/<scope__name>/` folder that stands beside the program:
// its published files at the linked version. Its path stays the installed one, so its dependencies still come from the app's
// `node_modules`, the nested ones included.
import { existsSync, readFileSync, realpathSync } from 'node:fs'
import { join, sep } from 'node:path'
import { fileURLToPath, pathToFileURL } from 'node:url'
import disk from 'bare-pack/fs'
import semver from 'bare-semver'
import { isFields } from './findings.js'

const { readModule, listPrefix, resolveModule } = disk

/** The name a program registers an add-on under: `@scope/name` is `scope__name`. */
export const addonName = (name) => name.replace(/\//g, '__').replace(/^@/, '')

export const sameMajor = (a, b) => a.split('.')[0] === b.split('.')[0]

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

/** The range the package.json in `dir` asks of the dependency `name`, when `version` is outside it. A range that is no version range says nothing. */
export function rangeRefusing (dir, name, version) {
  const fields = packageFields(dir)
  for (const key of ['dependencies', 'optionalDependencies', 'peerDependencies']) {
    const listed = fields[key]
    const range = isFields(listed) ? listed[name] : undefined
    if (typeof range !== 'string' || range === '' || range === '*') continue
    try {
      return semver.satisfies(version, range) ? undefined : range
    } catch {
      return undefined
    }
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
 * How `bare-pack` reads the files of a bundle, with `replaced` listing, by installed folder, the packages it took from `packages`.
 * `links` are the links of `modules`, the project's `node_modules`, that its own install script makes, by name: npm runs that script
 * for a plain `npm install` alone and takes the links out when it adds a package, so they are followed here whether they are there or not.
 */
export function linkedSources (linked, packages, modules = '', links = {}) {
  const replaced = new Map()
  const sources = new Map()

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
  function sourceOf (dir) {
    if (sources.has(dir)) return sources.get(dir)
    const { name, version } = packageFields(dir)
    let source
    if (typeof name === 'string' && typeof version === 'string') {
      const held = linkedVersions(linked, addonName(name))
      const from = join(packages, addonName(name))
      const found = packageFields(from).version
      if (!held.includes(version) && typeof found === 'string' && held.includes(found) && sameMajor(found, version)) {
        source = from
        replaced.set(dir, { name, installed: version, linked: found })
      }
    }
    sources.set(dir, source)
    return source
  }

  /** Where the bytes of `url` are, when a package of `packages` stands for the one it is in. */
  function standIn (url) {
    if (url.protocol !== 'file:') return undefined
    const found = installedAt(fileURLToPath(url))
    const source = found === undefined ? undefined : sourceOf(found.dir)
    if (found === undefined || source === undefined) return undefined
    return pathToFileURL(join(source, found.rest) + (url.pathname.endsWith('/') ? sep : ''))
  }

  return {
    replaced,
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
    // A file that only `packages/` holds has no real path of its own: it takes the one of the folder it stands in.
    resolveModule: async (asked) => {
      const url = followed(asked)
      if (standIn(url) === undefined) return await resolveModule(url)
      const found = installedAt(fileURLToPath(url))
      return pathToFileURL(join(realpathSync(found.dir), found.rest) + (url.pathname.endsWith('/') ? sep : ''))
    }
  }
}
