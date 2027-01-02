// @ts-check
// Native add-ons for code of the page: an Electron app that runs HyperDHT in its main process, where nothing starts a Bare worker. Each but the two of
// `STORAGE` is a small WebAssembly program of its own (`page/` of this repository) that the page loads on its own thread, so a site with those alone ships no
// `bare.wasm` and needs no cross-origin isolation. Those two are reached in `bare.wasm`, and need it. The ones a page cannot have are modules that refuse
// (`refused.js`).
//
// An add-on's JavaScript fits only the binding of its own version, so the page gets both from here, whatever version is installed.
import { existsSync, readFileSync, realpathSync } from 'node:fs'
import { createRequire } from 'node:module'
import { dirname, join, relative, sep } from 'node:path'
import { fileURLToPath } from 'node:url'
import { hint, warning } from './findings.js'
import { packageFields } from './linked.js'
import { answersFor } from './majors.js'
import { readProjectFile } from './project-file.js'
import { refusedText } from './refused.js'
import { isFile } from './workers.js'
import * as words from './words.js'

/** What of it a package's own users load. */
const MAIN = { 'crc-native': 'index.js', 'quickbit-native': 'index.js', 'rabin-native': 'index.js', 'simdle-native': 'index.js', 'sodium-native': 'index.js', 'udx-native': 'lib/udx.js', 'rocksdb-native': 'index.js', 'fs-native-extensions': 'index.js' }
/** The add-ons that are one program's (`bare.wasm`, running `page/storage/helper.js`), and not a program each. */
export const STORAGE = ['fs-native-extensions', 'rocksdb-native']
export const PAGE_ADDONS = Object.keys(MAIN)
/** What of an app usually stands on an add-on a page may be without. One with no page of its own here, and any of the ones above that a site's page is without, refuses by name. */
const WORKER_ONLY = { 'fs-native-extensions': 'the lock of a file', 'mprotect-native': '', 'rocksdb-native': 'Corestore, and the storage of Hypercore' }
export const ADDONS = [...PAGE_ADDONS.filter((name) => !Object.hasOwn(WORKER_ONLY, name)), ...Object.keys(WORKER_ONLY)]

/** The text of the module that stands for the add-on `name`. `atOnce`: something that asks for it has a way without it. */
export const refusedModule = (name, atOnce) => refusedText({ what: name, why: words.notInPage(WORKER_ONLY[name] ?? ''), atOnce })

/** The Worker that keeps the time of a hidden tab (`runtime/page/clock.cjs`), for a page that holds connections. */
const { source: CLOCK } = createRequire(import.meta.url)('./runtime/page/clock.cjs')

const OWN = fileURLToPath(new URL('../page/', import.meta.url))
const RUNTIME = fileURLToPath(new URL('./runtime/page/load.cjs', import.meta.url))
export const STORAGE_RUNTIME = fileURLToPath(new URL('./runtime/page/storage/page.cjs', import.meta.url))
/** The thread that holds the page's file locks (`runtime/page/storage/lock-thread.cjs`). */
const { source: LOCKS } = createRequire(import.meta.url)('./runtime/page/storage/lock-thread.cjs')

/** Whether the folder `own` has the storage add-ons for a page: a package built without `page/` has none. */
export const hasStorage = (own = OWN) => STORAGE.every((name) => packageFields(join(own, name)).version !== undefined)

/**
 * The add-ons of `found` (each with the folders it is installed in) that the page gets, from the folder `own`: what stands in for each package, and
 * the files of the site. None where this package has no `page/`, as one that was built without it.
 * @param {Map<string, Set<string>>} found
 */
export function pageAddons (found, own = OWN) {
  const addons = []
  const findings = []
  for (const [name, folders] of found) {
    const { version } = packageFields(join(own, name))
    if (version === undefined) continue
    const installed = [...new Set([...folders].map((folder) => packageFields(folder).version).filter((one) => typeof one === 'string'))]
    const other = installed.find((one) => !answersFor(name, one, version))
    if (other !== undefined) findings.push(warning(words.PROJECT_FILE, words.pageAddonMajor(name, other, version)))
    else addons.push({ name, version, installed, main: join(own, name, MAIN[name]), program: STORAGE.includes(name) ? undefined : join(own, `${name}.node.wasm`) })
  }
  if (addons.length === 0) return { addons, files: {}, findings }
  const notices = join(own, 'THIRD-PARTY-NOTICES')
  const files = Object.fromEntries(addons.filter((one) => one.program !== undefined).map(({ name, program }) => [`${name}.node.wasm`, program]))
  if (addons.some((one) => STORAGE.includes(one.name))) Object.assign(files, { 'storage.bundle': join(own, 'storage.bundle'), 'page-locks.js': Buffer.from(LOCKS) })
  return {
    addons,
    files: { ...files, ...(addons.some((one) => one.name === 'udx-native') ? { 'page-clock.js': Buffer.from(CLOCK) } : {}), ...(existsSync(notices) ? { 'PAGE-THIRD-PARTY-NOTICES': notices } : {}) },
    findings
  }
}

/**
 * Packages that stand on the add-on and give a browser another module in place of theirs, as `hyperdht` gives one that throws: by name, the module of
 * theirs that Node gets. `folders` are where they are installed.
 */
export function asInNode (folders) {
  const found = {}
  for (const folder of folders) {
    const { name, browser, main = 'index.js' } = packageFields(folder)
    const file = [main, `${main}.js`, join(main, 'index.js')].map((path) => join(folder, path)).find((path) => isFile(path))
    if (typeof name === 'string' && typeof browser === 'string' && file !== undefined) found[name] ??= file
  }
  return found
}

/**
 * The module of the shim that holds the open files of the app's page: the chunk its `fs` takes the table from, in the shim the app's SDK
 * bundles with. The shim says it nowhere, so it is found by what it holds; a shim laid out another way is a finding.
 */
export function openFilesOf (dir) {
  const app = createRequire(join(dir, 'package.json'))
  for (const from of [() => createRequire(app.resolve('orivon-sdk')), () => app]) {
    try {
      const fs = join(dirname(from().resolve('orivon-shim/aliases')), 'node', 'fs.js')
      for (const [, path] of readFileSync(fs, 'utf8').matchAll(/from\s*["'](\.\.?\/[^"']+)["']/g)) {
        const file = join(dirname(fs), path)
        const text = readFileSync(file, 'utf8')
        if (/^var openFiles = /m.test(text) && /^export \{[^}]*\bopenFiles\b/m.test(text)) return file
      }
    } catch {}
  }
  return undefined
}

/** The version of the shim that `openFiles`, a file of it, belongs to. */
export function shimVersionOf (openFiles) {
  for (let dir = dirname(openFiles); dirname(dir) !== dir; dir = dirname(dir)) {
    const { name, version } = packageFields(dir)
    if (name === 'orivon-shim') return version
  }
  return undefined
}

/** What the build says of them. */
export const pageFound = (addons, name, programBytes) => hint(words.PROJECT_FILE, words.pageAddons(addons.map((one) => ({
  ...one, bytes: one.program === undefined ? programBytes : readFileSync(one.program).length, other: one.installed.filter((version) => version !== one.version)
})), name))

/** The ports a socket that asks for any is given one of: what the site asks to bind, since the page picks it (`runtime/page/host.cjs`). */
export function portsFor (dir) {
  const bind = readProjectFile(dir).capabilities?.net?.udp?.bind
  const written = bind?.network ?? bind?.local
  if (!Array.isArray(written)) return undefined
  const ranges = written.filter((one) => typeof one === 'string' && /^\d+(-\d+)?$/.test(one)).map((one) => { const [from, to = from] = one.split('-').map(Number); return [from, to] })
  return ranges.length === 0 ? undefined : ranges
}

/** HyperDHT opens two sockets, and up to this many at once to get through a router that gives each address another port. */
const PUNCHED = 256

/** What a list of ports the developer wrote is too short for. */
export function fewPorts (ranges) {
  const count = ranges?.reduce((sum, [from, to]) => sum + to - from + 1, 0)
  return count === undefined || count >= PUNCHED ? [] : [warning(words.PROJECT_FILE, words.pageFewPorts(count, PUNCHED))]
}

/** The module that stands in for a package: it says where the site has the add-on, then loads the package. */
export function pageModule (scratch, { name, main }, { address, ports, storage, openFiles }) {
  const from = (path) => {
    const there = relative(realpathSync(scratch), path).split(sep).join('/')
    return JSON.stringify(there.startsWith('.') ? there : `./${there}`)
  }
  const [runtime, place] = STORAGE.includes(name)
    ? [STORAGE_RUNTIME, { address, ...storage }]
    : [RUNTIME, { address, ...(ports === undefined ? {} : { ports }) }]
  // The shim's table of open files, the same module its `fs` has: a lock is on the file a descriptor is (storage/files.cjs).
  const open = STORAGE.includes(name) && openFiles !== undefined ? `\nrequire(${from(runtime)}).place.open = require(${from(openFiles)}).openFiles` : ''
  return `Object.assign(require(${from(runtime)}).place, ${JSON.stringify(place)})${open}
module.exports = require(${from(main)})
`
}
