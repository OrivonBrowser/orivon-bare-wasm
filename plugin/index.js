// @ts-check
// orivon-bare-wasm as a plugin of orivon-sdk: a Pear desktop app's Bare workers run as WebAssembly in the page. `setup` finds
// the workers and answers the packages the page's code loads to start one; `build` bundles each worker beside `bare.wasm`.
import { createHash } from 'node:crypto'
import { fileURLToPath } from 'node:url'
import { bundleOf } from './bundle.js'
import { hint, warning } from './findings.js'
import { udpFor } from './network.js'
import { findProgram } from './program.js'
import { startOf } from './runtime/start.js'
import { writeScratch } from './scratch.js'
import { findWorkers } from './workers.js'
import * as words from './words.js'

/** Native add-ons a page's code may require on the way to a worker's start: each throws when it is called, not when it is loaded. */
const ADDONS = ['fs-native-extensions', 'rocksdb-native', 'sodium-native', 'udx-native']

const runtime = (name) => fileURLToPath(new URL(`./runtime/${name}`, import.meta.url))
const sha256 = (bytes) => createHash('sha256').update(bytes).digest('hex')
const urlPath = (entry) => entry.split('/').map(encodeURIComponent).join('/')

/** Each finding once. */
const once = (findings) => [...new Map(findings.map((one) => [`${one.level} ${one.file} ${one.what}`, one])).values()]

/** The findings of a worker that was guessed: what stops its bundle is a warning that says it is left out. */
function ofGuess (entry, made) {
  if (made.bytes !== undefined) return made.findings
  const reasons = made.findings.filter((one) => one.level === 'problem').map((one) => `${one.file} ${one.what}`)
  return [...made.findings.filter((one) => one.level !== 'problem'), warning(entry, words.guessLeftOut(reasons.join('; ')))]
}

async function build (app, workers, scratch) {
  const names = [...workers.named, ...workers.guessed]
  if (names.length === 0) {
    writeScratch(scratch, { cwd: app.appPath, workers: {} })
    return { findings: [] }
  }
  const found = findProgram(app.env)
  if (found.program === undefined) return { findings: found.findings }
  const { program } = found

  const findings = []
  const bundles = new Map()
  for (const entry of names) {
    const made = await bundleOf(app.dir, entry, program, app.address.slice(1))
    findings.push(...(workers.named.includes(entry) ? made.findings : ofGuess(entry, made)))
    if (made.bytes !== undefined) bundles.set(entry, made.bytes)
  }
  if (findings.some((one) => one.level === 'problem')) return { findings: once(findings) }

  const data = {
    program: { url: `${app.address}bare.wasm`, sha256: program.sha256 },
    cwd: app.appPath,
    ...(program.bare === undefined ? {} : { bare: program.bare }),
    workers: Object.fromEntries([...bundles].map(([entry, bytes]) => [entry, { url: `${app.address}${urlPath(entry)}.bundle`, sha256: sha256(bytes) }]))
  }
  writeScratch(scratch, data)
  if (bundles.size === 0) return { findings: once(findings) }

  const files = { 'bare.wasm': program.bytes }
  for (const [entry, bytes] of bundles) files[`${entry}.bundle`] = bytes
  if (program.notices === undefined) findings.push(warning('THIRD-PARTY-NOTICES', words.noNotices))
  else files['THIRD-PARTY-NOTICES'] = program.notices

  const size = program.bytes.length + [...bundles.values()].reduce((sum, one) => sum + one.length, 0)
  findings.push(hint(app.address.slice(1), words.bundled(bundles.size, size)))
  const [first] = bundles.keys()
  return { files, early: startOf(data, first), findings: once(findings) }
}

/** @type {{ api: 1, setup: (app: any) => object }} */
const plugin = {
  api: 1,
  setup (app) {
    const workers = findWorkers(app)
    const scratch = writeScratch(app.scratch)
    const { concurrentSockets } = app.limits
    const findings = [...workers.findings]
    const names = [...workers.named, ...workers.guessed]
    return {
      imports: {
        'bare-sidecar': scratch.sidecar,
        'pear-runtime': scratch.pearRuntime,
        corestore: { file: runtime('corestore.js'), since: 7 },
        hyperswarm: { file: runtime('hyperswarm.js'), since: 4 }
      },
      deferAddons: ADDONS,
      // Hole punching opens up to 256 sockets, and a Bare process has a disk: the site's own private files.
      ...(names.length === 0 ? {} : { manifest: { crossOriginIsolated: true, capabilities: { fs: {}, net: { concurrentSockets, ...udpFor(app.dir, names, app.sources()) } } }, sources: names }),
      findings,
      build: async () => (findings.some((one) => one.level === 'problem') ? { findings: [] } : await build(app, workers, app.scratch))
    }
  }
}

export default plugin
