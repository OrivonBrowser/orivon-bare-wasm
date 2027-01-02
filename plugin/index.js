// @ts-check
// orivon-bare-wasm as a plugin of orivon-sdk: a Pear desktop app's Bare workers, a server that runs under Bare, or a program of
// the terminal, run as WebAssembly in the page. `setup` finds the workers and answers what the page's code loads to start one; `build` bundles
// each beside `bare.wasm`. Code of the page that stands on `udx-native`, `sodium-native` or another add-on of `page/` itself gets them as add-ons of its
// own thread (`page.js`). `createPlugin` makes the same plugin over another program, for a package that brings one with more
// add-ons (`packs.js`).
import { createHash } from 'node:crypto'
import { createRequire } from 'node:module'
import { readFileSync, readdirSync, realpathSync, statSync } from 'node:fs'
import { join, posix, relative, sep } from 'node:path'
import { fileURLToPath } from 'node:url'
import semver from 'bare-semver'
import { bundleOf } from './bundle.js'
import { hint, problem, warning } from './findings.js'
import { answersTcp, reached, standingOn, tcpFor, udpFor } from './network.js'
import { mediaPins, mediaProgram, pinFor } from './media.js'
import { listedPack } from './pack-listed.js'
import { ADDONS, PAGE_ADDONS, STORAGE, STORAGE_RUNTIME, asInNode, fewPorts, openFilesOf, pageAddons, pageFound, pageModule, portsFor, hasStorage, refusedModule, shimVersionOf } from './page.js'
import { findProgram } from './program.js'
import { startOf } from './runtime/start.js'
import { writePageModule, writeScratch } from './scratch.js'
import { findWorkers, pageSide } from './workers.js'
import * as words from './words.js'

/** The packages a page gets a module of the plugin's for, each from the major version on that it stands for. */
const ANSWERED = { 'bare-sidecar': 0, 'pear-runtime': 0, 'pear-run': 0, corestore: 7 }
const HYPERSWARM = 4
/** A file of `server.files` or `terminal.files` larger than this is written into the site's files after the program started, not handed to its start. */
export const LATER_ABOVE = 1024 * 1024

const runtime = (name) => fileURLToPath(new URL(`./runtime/${name}`, import.meta.url))
const sha256 = (bytes) => createHash('sha256').update(bytes).digest('hex')
const urlPath = (entry) => entry.split('/').map(encodeURIComponent).join('/')

/** What orivon.json says the page runs under Bare, where it says it: a server with its own pages, or a program in a terminal. */
const programOf = (app) => app.server ?? app.terminal

/** Each finding once. */
const once = (findings) => [...new Map(findings.map((one) => [`${one.level} ${one.file} ${one.what}`, one])).values()]

/** The add-ons the page's own code gets, and `waited`, the ones it does without where it has none. The sockets stay with a worker that has them: Hyperswarm belongs there. */
function addonsOfPage (app, workers, folder) {
  const waited = new Set()
  if (programOf(app) !== undefined) return { addons: [], files: {}, findings: [], instead: {}, waited }
  const { files, sources } = pageSide(app, workers)
  const inWorker = workers.length > 0 && reached(app.dir, workers, app.sources(), ['udx-native']).size > 0
  // A Corestore is the page's own where this package has the storage add-ons for a page; elsewhere the plugin's module stands for it.
  const { corestore, ...answered } = ANSWERED
  if (!hasStorage(folder)) answered.corestore = corestore
  const found = reached(app.dir, files, sources, ADDONS, { browser: app.electron === undefined, answered: { ...answered, ...(inWorker ? { hyperswarm: HYPERSWARM } : {}) }, waited })
  for (const name of ADDONS) if (!PAGE_ADDONS.includes(name)) found.delete(name)
  if (inWorker) found.delete('udx-native')
  const own = pageAddons(found, folder)
  return { ...own, waited, instead: own.addons.some((one) => one.name === 'udx-native') ? asInNode(standingOn(app.dir, files, sources, 'udx-native')) : {} }
}

/** The build of `b4a` that Node gets, where the app has it. */
function nodeBuffers (dir) {
  try {
    return { b4a: createRequire(join(dir, 'package.json')).resolve('b4a') }
  } catch {
    return {}
  }
}

/** Where `name` is, from `file` or, installed below them only, from the packages that bring it: `through`, each looked for from the one before. */
function resolveThrough (file, through, name) {
  let from = file
  for (const step of [...through, undefined]) {
    try { return createRequire(from).resolve(name) } catch {}
    if (step === undefined) return undefined
    try { from = createRequire(from).resolve(step) } catch {}
  }
}

/**
 * `device-file`, which `corestore` stamps a folder with, as the page loads it: it reads the platform as it loads, and has to read the one
 * `bare.wasm` says. Otherwise a folder the page made is refused by the site's own worker, and the other way round. The platform is
 * changed before it loads and given back after.
 */
function deviceFileOfPage (app) {
  const real = resolveThrough(join(app.dir, 'package.json'), ['corestore', 'hypercore', 'hypercore-storage'], 'device-file')
  if (real === undefined) return {}
  const from = (path) => {
    const there = relative(realpathSync(app.scratch), path).split(sep).join('/')
    return JSON.stringify(there.startsWith('.') ? there : `./${there}`)
  }
  writePageModule(app.scratch, 'device-file-before', () => `const was = Object.getOwnPropertyDescriptor(process, 'platform')
Object.defineProperty(process, 'platform', { configurable: true, enumerable: true, writable: true, value: 'wasix' })
module.exports = () => { was === undefined ? delete process.platform : Object.defineProperty(process, 'platform', was) }
`)
  return {
    'device-file': writePageModule(app.scratch, 'device-file', () => `const restore = require('./device-file-before.cjs')
const DeviceFile = require(${from(real)})
restore()
// It takes its lock in the call, just after the file is open: the page's thread of locks has had its turn by then, the first time too.
const { locksReady } = require(${from(STORAGE_RUNTIME)})
const { _open } = DeviceFile.prototype
const { validate } = DeviceFile
DeviceFile.prototype._open = async function () { await locksReady(); return _open.call(this) }
DeviceFile.validate = async function (...args) { await locksReady(); return validate.apply(this, args) }
module.exports = DeviceFile
`)
  }
}

/** Where the page has the program the storage packages run in, and the script it runs; the program goes into the site's files as a worker's does. */
function storageOfPage (app, own, programPath, findings, workers) {
  const found = findProgram(app.env, programPath)
  if (found.program === undefined) {
    findings.push(...found.findings)
    return undefined
  }
  const { program } = found
  const openFiles = openFilesOf(app.dir)
  if (openFiles === undefined) {
    findings.push(problem(words.PROJECT_FILE, words.noShim))
    return undefined
  }
  const shim = shimVersionOf(openFiles)
  // A file has one number for the page and for a program from 0.17.1 on.
  if (workers > 0 && shim !== undefined && !semver.satisfies(shim, '>=0.17.1')) findings.push(warning(words.PROJECT_FILE, words.oldShim(shim)))
  const helper = readFileSync(own.files['storage.bundle'])
  own.files['bare.wasm'] = program.bytes
  if (program.notices === undefined) findings.push(warning('THIRD-PARTY-NOTICES', words.noNotices))
  else own.files['THIRD-PARTY-NOTICES'] = program.notices
  return {
    program: { url: `${app.address}bare.wasm`, sha256: program.sha256 },
    helper: { url: `${app.address}storage.bundle`, sha256: sha256(helper) },
    openFiles,
    bytes: program.bytes.length + helper.length
  }
}

/** The findings of a worker that was guessed: what stops its bundle is a warning that says it is left out. */
function ofGuess (entry, made, name) {
  if (made.bytes !== undefined) return made.findings
  const reasons = made.findings.filter((one) => one.level === 'problem').map((one) => `${one.file} ${one.what}`)
  return [...made.findings.filter((one) => one.level !== 'problem'), warning(entry, words.guessLeftOut(reasons.join('; '), name))]
}

/** The files of `server.files` or `terminal.files`, folders followed, too large for the start: their paths as the program has them, and their size. */
function largeFiles (app) {
  const paths = []
  let bytes = 0
  const visit = (from) => {
    let found
    try {
      found = statSync(join(app.dir, from))
    } catch {
      return
    }
    if (found.isDirectory()) {
      const entries = readdirSync(join(app.dir, from)).sort()
      // The SDK leaves out a compressed copy of a file that stands beside it.
      for (const entry of entries) if (!entries.includes(entry.replace(/\.(?:br|gz|zst)$/, '')) || !/\.(?:br|gz|zst)$/.test(entry)) visit(posix.join(from, entry))
    } else if (found.size > LATER_ABOVE) {
      paths.push(posix.join(app.appPath, from))
      bytes += found.size
    }
  }
  for (const listed of programOf(app).files) visit(posix.normalize(listed))
  return { paths, bytes }
}

async function build (app, workers, page, name, own, links, media) {
  const pageOnly = Object.keys(page.files).length === 0 ? {} : { files: page.files }
  const names = [...workers.named, ...workers.guessed]
  if (names.length === 0) {
    writeScratch(app.scratch, { ...(name === words.NAME ? {} : { name }), cwd: app.appPath, workers: {} })
    return { ...pageOnly, findings: [] }
  }
  const found = findProgram(app.env, own)
  if (found.program === undefined) return { findings: found.findings }
  let { program } = found
  let file = 'bare.wasm'

  const bundleAll = async (unused) => {
    const made = []
    for (const entry of names) made.push([entry, await bundleOf(app.dir, entry, program, name, links, unused)])
    return made
  }
  let all = await bundleAll()
  const findings = []
  // An app that loads an add-on for pictures, sound or video gets the program of this release that has it.
  const wanted = new Set(all.flatMap(([, made]) => made.wanted ?? []))
  const pin = pinFor(media, wanted, all.some(([, made]) => made.video === true))
  if (pin !== undefined) {
    const other = await mediaProgram(pin, { env: app.env, appDir: app.dir })
    if (other.program === undefined) return { findings: other.findings }
    program = other.program
    file = pin.file.replace(/(\.tar)?\.gz$/, '.wasm')
    findings.push(hint(app.address.slice(1), words.mediaChosen(file, [...wanted].filter((one) => pin.addons.includes(one)).sort(), name)))
    // `bare-media` names bare-ffmpeg also where the app stays with pictures.
    all = await bundleAll(new Set(pin.addons.includes('bare-ffmpeg') || all.some(([, made]) => made.video === true) ? [] : ['bare-ffmpeg']))
  }

  const bundles = new Map()
  const replaced = new Map()
  const placed = new Set()
  const network = new Set()
  for (const [entry, made] of all) {
    findings.push(...(workers.named.includes(entry) ? made.findings : ofGuess(entry, made, name)))
    if (made.bytes !== undefined) bundles.set(entry, made.bytes)
    for (const one of made.replaced ?? []) replaced.set(`${one.name}@${one.installed}`, one)
    for (const one of made.placed ?? []) placed.add(`${one.name}@${one.version}`)
    for (const one of made.network ?? []) network.add(one)
  }
  if (replaced.size > 0) findings.push(hint(app.address.slice(1), words.addonsReplaced([...replaced.values()], name, [...placed].sort())))
  if (network.size > 0 && !answersTcp(app.dir)) findings.push(hint(words.PROJECT_FILE, words.packagesReach([...network].sort())))
  if (findings.some((one) => one.level === 'problem')) return { findings: once(findings) }

  const run = programOf(app)
  const large = run === undefined ? undefined : largeFiles(app)
  // Only a pack's messages in the page need to know its name.
  const data = {
    ...(name === words.NAME ? {} : { name }),
    program: { url: `${app.address}${file}`, sha256: program.sha256 },
    cwd: app.appPath,
    ...(program.bare === undefined ? {} : { bare: program.bare }),
    ...(large === undefined ? {} : { later: large.paths }),
    workers: Object.fromEntries([...bundles].map(([entry, bytes]) => [entry, { url: `${app.address}${urlPath(entry)}.bundle`, sha256: sha256(bytes) }]))
  }
  writeScratch(app.scratch, data)
  if (bundles.size === 0) return { ...pageOnly, findings: once(findings) }

  const files = { ...page.files, [file]: program.bytes }
  for (const [entry, bytes] of bundles) files[`${entry}.bundle`] = bytes
  if (program.notices === undefined) findings.push(warning('THIRD-PARTY-NOTICES', words.noNotices))
  else files['THIRD-PARTY-NOTICES'] = program.notices

  const size = program.bytes.length + [...bundles.values()].reduce((sum, one) => sum + one.length, 0)
  findings.push(hint(app.address.slice(1), words.bundled(bundles.size, size, name, app.server !== undefined ? 'server' : app.terminal !== undefined ? 'program' : 'worker', file)))
  if (large !== undefined && large.paths.length > 0) findings.push(hint(words.PROJECT_FILE, words.filesLater(large.paths.length, large.bytes, name, app.server === undefined ? 'terminal' : 'server')))
  const [first] = bundles.keys()
  // Only an Electron app's boot can start a program ahead; any other site would be told that it is ignored.
  return { files, ...(app.electron === undefined ? {} : { early: startOf(data, first) }), findings: once(findings) }
}

/**
 * The plugin under the package name `name`, over the program at `program`: a folder that holds `bare.wasm`, `linked.json`,
 * `packages/` and `THIRD-PARTY-NOTICES`, or the file `bare.wasm` itself; this package's own where it is left out. `links` are links the
 * app's own install script makes in `node_modules`, a name to the package it leads to: `{ events: 'bare-events' }`. `page` is the folder of the
 * add-ons of the page's thread, this package's own where it is left out. `media` are the pins of the programs with more add-ons that a build may
 * fetch (`media.js`), this package's own where it is left out and the program is its own.
 * @param {{ name?: string, program?: string | URL, links?: Record<string, string>, page?: string, media?: object[] }} [given]
 * @returns {{ api: 1, setup: (app: any) => object }}
 */
export function createPlugin ({ name = words.NAME, program, links = {}, page: pageFolder, media } = {}) {
  const programFile = () => {
    if (program === undefined) return undefined
    const path = program instanceof URL ? fileURLToPath(program) : program
    try {
      return statSync(path).isDirectory() ? join(path, 'bare.wasm') : path
    } catch {
      return path
    }
  }
  return {
    api: 1,
    setup (app) {
      if (name === words.NAME) {
        const pack = listedPack(app.dir)
        if (pack !== undefined) return { findings: [hint(words.PROJECT_FILE, words.stepsAside(pack, Object.keys(app.options).length > 0))] }
      }
      // A program something else runs is none of this plugin's.
      const run = programOf(app)
      if (run !== undefined && run.with !== 'bare') return {}
      const workers = findWorkers(app, name)
      const scratch = writeScratch(app.scratch)
      const { concurrentSockets } = app.limits
      const names = [...workers.named, ...workers.guessed]
      const own = addonsOfPage(app, names, pageFolder)
      const has = (addon) => own.addons.some((one) => one.name === addon)
      const findings = [...workers.findings.filter((one) => one !== workers.none || own.addons.length === 0), ...own.findings]
      const stored = STORAGE.some(has)
      const storage = stored ? storageOfPage(app, own, programFile(), findings, names.length) : undefined
      if (own.addons.length > 0) findings.push(pageFound(own.addons, name, storage?.bytes ?? 0))
      // Hole punching opens up to 256 sockets, and a Bare process has a disk: the site's own private files. The page's own thread needs neither files nor isolation.
      const { findings: unread, ...tcp } = names.length === 0 ? { findings: [] } : tcpFor(app.dir, names, app.sources())
      findings.push(...unread)
      const net = { net: { concurrentSockets, ...tcp, ...udpFor(app.dir, names, app.sources(), has('udx-native')) } }
      // The storage packages need what a worker that has them needs: files, and isolation, for the lock that answers in the call.
      const asks = names.length > 0
        ? { manifest: { crossOriginIsolated: true, capabilities: { fs: {}, ...net } }, sources: names }
        : stored
          ? { manifest: { crossOriginIsolated: true, capabilities: { fs: {}, ...(has('udx-native') ? net : {}) } } }
          : has('udx-native') ? { manifest: { capabilities: net } } : {}
      const where = { address: app.address, ports: portsFor(app.dir), storage: storage === undefined ? {} : { program: storage.program, helper: storage.helper }, openFiles: storage?.openFiles }
      if (has('udx-native')) findings.push(...fewPorts(where.ports))
      // A bundle has one `require` for all its modules, and a package that finds its add-on by `require.addon` would take the one an earlier package left there: each has a module of its own.
      const absent = ADDONS.filter((addon) => !has(addon))
      const page = run !== undefined
        ? { [app.server === undefined ? 'terminals' : 'servers']: { bare: scratch.server } }
        : {
            imports: {
              'bare-sidecar': scratch.sidecar,
              'pear-runtime': scratch.pearRuntime,
              'pear-run': scratch.pearRun,
              ...(has('rocksdb-native') ? {} : { corestore: { file: runtime('corestore.js'), since: ANSWERED.corestore } }),
              ...(has('udx-native') ? {} : { hyperswarm: { file: runtime('hyperswarm.js'), since: HYPERSWARM } }),
              ...own.instead,
              // `b4a` gives a browser a build that answers Uint8Array: the code of an app's main process has Buffers.
              ...(stored ? nodeBuffers(app.dir) : {}),
              ...(stored ? deviceFileOfPage(app) : {}),
              ...Object.fromEntries(own.addons.map((addon) => [addon.name, writePageModule(app.scratch, addon.name, (folder) => pageModule(folder, addon, where))])),
              ...Object.fromEntries(absent.map((addon) => [addon, writePageModule(app.scratch, addon, () => refusedModule(addon, own.waited.has(addon)))]))
            },
            ...(workers.runsBare === true ? { wraps: { child_process: scratch.childProcess } } : {}),
            deferAddons: absent
          }
      return {
        ...page,
        ...asks,
        findings,
        build: async () => (findings.some((one) => one.level === 'problem') ? { findings: [] } : await build(app, workers, own, name, programFile(), links, media ?? (program === undefined && !app.env[words.PROGRAM_ENV] ? mediaPins() : [])))
      }
    }
  }
}

export default createPlugin()
