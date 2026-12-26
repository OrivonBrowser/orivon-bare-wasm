// @ts-check
// orivon-bare-wasm as a plugin of orivon-sdk: a Pear desktop app's Bare workers, or a server that runs under Bare, run as
// WebAssembly in the page. `setup` finds the workers and answers what the page's code loads to start one; `build` bundles
// each beside `bare.wasm`. `createPlugin` makes the same plugin over another program, for a package that brings one with
// more add-ons (`packs.js`).
import { createHash } from 'node:crypto'
import { readdirSync, statSync } from 'node:fs'
import { join, posix } from 'node:path'
import { fileURLToPath } from 'node:url'
import { bundleOf } from './bundle.js'
import { hint, warning } from './findings.js'
import { udpFor } from './network.js'
import { listedPack } from './pack-listed.js'
import { findProgram } from './program.js'
import { startOf } from './runtime/start.js'
import { writeScratch } from './scratch.js'
import { findWorkers } from './workers.js'
import * as words from './words.js'

/** Native add-ons a page's code may require on the way to a worker's start: each throws when it is called, not when it is loaded. */
const ADDONS = ['fs-native-extensions', 'rocksdb-native', 'sodium-native', 'udx-native']
/** A file of `server.files` larger than this is written into the site's files after the server started, not handed to its start. */
export const LATER_ABOVE = 1024 * 1024

const runtime = (name) => fileURLToPath(new URL(`./runtime/${name}`, import.meta.url))
const sha256 = (bytes) => createHash('sha256').update(bytes).digest('hex')
const urlPath = (entry) => entry.split('/').map(encodeURIComponent).join('/')

/** Each finding once. */
const once = (findings) => [...new Map(findings.map((one) => [`${one.level} ${one.file} ${one.what}`, one])).values()]

/** The findings of a worker that was guessed: what stops its bundle is a warning that says it is left out. */
function ofGuess (entry, made, name) {
  if (made.bytes !== undefined) return made.findings
  const reasons = made.findings.filter((one) => one.level === 'problem').map((one) => `${one.file} ${one.what}`)
  return [...made.findings.filter((one) => one.level !== 'problem'), warning(entry, words.guessLeftOut(reasons.join('; '), name))]
}

/** The files of `server.files`, folders followed, too large for the start: their paths as the server has them, and their size. */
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
  for (const listed of app.server.files) visit(posix.normalize(listed))
  return { paths, bytes }
}

async function build (app, workers, name, own, links) {
  const names = [...workers.named, ...workers.guessed]
  if (names.length === 0) {
    writeScratch(app.scratch, { ...(name === words.NAME ? {} : { name }), cwd: app.appPath, workers: {} })
    return { findings: [] }
  }
  const found = findProgram(app.env, own)
  if (found.program === undefined) return { findings: found.findings }
  const { program } = found

  const findings = []
  const bundles = new Map()
  const replaced = new Map()
  for (const entry of names) {
    const made = await bundleOf(app.dir, entry, program, name, links)
    findings.push(...(workers.named.includes(entry) ? made.findings : ofGuess(entry, made, name)))
    if (made.bytes !== undefined) bundles.set(entry, made.bytes)
    for (const one of made.replaced ?? []) replaced.set(`${one.name}@${one.installed}`, one)
  }
  if (replaced.size > 0) findings.push(hint(app.address.slice(1), words.addonsReplaced([...replaced.values()], name)))
  if (findings.some((one) => one.level === 'problem')) return { findings: once(findings) }

  const large = app.server === undefined ? undefined : largeFiles(app)
  // Only a pack's messages in the page need to know its name.
  const data = {
    ...(name === words.NAME ? {} : { name }),
    program: { url: `${app.address}bare.wasm`, sha256: program.sha256 },
    cwd: app.appPath,
    ...(program.bare === undefined ? {} : { bare: program.bare }),
    ...(large === undefined ? {} : { later: large.paths }),
    workers: Object.fromEntries([...bundles].map(([entry, bytes]) => [entry, { url: `${app.address}${urlPath(entry)}.bundle`, sha256: sha256(bytes) }]))
  }
  writeScratch(app.scratch, data)
  if (bundles.size === 0) return { findings: once(findings) }

  const files = { 'bare.wasm': program.bytes }
  for (const [entry, bytes] of bundles) files[`${entry}.bundle`] = bytes
  if (program.notices === undefined) findings.push(warning('THIRD-PARTY-NOTICES', words.noNotices))
  else files['THIRD-PARTY-NOTICES'] = program.notices

  const size = program.bytes.length + [...bundles.values()].reduce((sum, one) => sum + one.length, 0)
  findings.push(hint(app.address.slice(1), words.bundled(bundles.size, size, name, app.server === undefined ? 'worker' : 'server')))
  if (large !== undefined && large.paths.length > 0) findings.push(hint(words.PROJECT_FILE, words.filesLater(large.paths.length, large.bytes, name)))
  const [first] = bundles.keys()
  // Only an Electron app's boot can start a program ahead; any other site would be told that it is ignored.
  return { files, ...(app.electron === undefined ? {} : { early: startOf(data, first) }), findings: once(findings) }
}

/**
 * The plugin under the package name `name`, over the program at `program`: a folder that holds `bare.wasm`, `linked.json`,
 * `packages/` and `THIRD-PARTY-NOTICES`, or the file `bare.wasm` itself; this package's own where it is left out. `links` are links the
 * app's own install script makes in `node_modules`, a name to the package it leads to: `{ events: 'bare-events' }`.
 * @param {{ name?: string, program?: string | URL, links?: Record<string, string> }} [given]
 * @returns {{ api: 1, setup: (app: any) => object }}
 */
export function createPlugin ({ name = words.NAME, program, links = {} } = {}) {
  const own = () => {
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
      // A server something else runs is none of this plugin's.
      if (app.server !== undefined && app.server.with !== 'bare') return {}
      const workers = findWorkers(app, name)
      const scratch = writeScratch(app.scratch)
      const { concurrentSockets } = app.limits
      const findings = [...workers.findings]
      const names = [...workers.named, ...workers.guessed]
      // Hole punching opens up to 256 sockets, and a Bare process has a disk: the site's own private files.
      const asks = names.length === 0 ? {} : { manifest: { crossOriginIsolated: true, capabilities: { fs: {}, net: { concurrentSockets, ...udpFor(app.dir, names, app.sources()) } } }, sources: names }
      const page = app.server !== undefined
        ? { servers: { bare: scratch.server } }
        : {
            imports: {
              'bare-sidecar': scratch.sidecar,
              'pear-runtime': scratch.pearRuntime,
              corestore: { file: runtime('corestore.js'), since: 7 },
              hyperswarm: { file: runtime('hyperswarm.js'), since: 4 }
            },
            deferAddons: ADDONS
          }
      return {
        ...page,
        ...asks,
        findings,
        build: async () => (findings.some((one) => one.level === 'problem') ? { findings: [] } : await build(app, workers, name, own(), links))
      }
    }
  }
}

export default createPlugin()
