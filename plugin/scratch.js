// @ts-check
// The modules the page's bundle takes from the plugin's scratch folder: the ones that stand in for `bare-sidecar`, `pear-runtime` and
// `pear-run`, the one in front of `child_process`, the ones in place of native add-ons (`page.js`), and the one that starts a server or a
// program of the terminal. They hand the runtime the data of the build, so the page fetches nothing
// to learn it. They name the runtime by a relative path, which also holds where this package is another's dependency, and no
// path of this machine is in them.
import { existsSync, mkdirSync, realpathSync, writeFileSync } from 'node:fs'
import { join, relative, sep } from 'node:path'
import { fileURLToPath } from 'node:url'

const RUNTIME = fileURLToPath(new URL('./runtime/', import.meta.url))

/** The specifier of the runtime module `name` from the folder `scratch`. */
const fromScratch = (scratch, name) => {
  const path = relative(realpathSync(scratch), join(RUNTIME, name)).split(sep).join('/')
  return path.startsWith('.') ? path : `./${path}`
}

const sidecarText = (scratch, data) => `import { sidecarFor } from ${JSON.stringify(fromScratch(scratch, 'sidecar.js'))}
export default sidecarFor(${JSON.stringify(data)})
`
const serverText = (scratch, data) => `import { serverFor } from ${JSON.stringify(fromScratch(scratch, 'server.js'))}
export default serverFor(${JSON.stringify(data)})
`
const pearRuntimeText = (scratch) => `import Sidecar from './bare-sidecar.mjs'
import { pearRuntimeFor } from ${JSON.stringify(fromScratch(scratch, 'pear-runtime.js'))}
const PearRuntime = pearRuntimeFor(Sidecar)
export default PearRuntime
export { PearRuntime }
`
const pearRunText = (scratch) => `import Sidecar from './bare-sidecar.mjs'
import { pearRunFor } from ${JSON.stringify(fromScratch(scratch, 'pear-run.js'))}
export default pearRunFor(Sidecar)
`
const childProcessText = (scratch, data) => `export * from 'child_process'
import behind from 'child_process'
import { spawnFor } from ${JSON.stringify(fromScratch(scratch, 'child-process.js'))}
export const spawn = spawnFor(${JSON.stringify(data)}, behind.spawn)
export default { ...behind, spawn }
`

/** Writes the module that stands in for the add-on `name` in the page (page.js) and answers its path. */
export function writePageModule (scratch, name, text) {
  const file = join(scratch, `${name}.cjs`)
  mkdirSync(scratch, { recursive: true })
  writeFileSync(file, text(scratch))
  return file
}

/** The paths of the modules in `scratch`. The one in front of `child_process` is no `.mjs`: the SDK gives a `require()` a CommonJS module of that very name, which a bundler takes for an ES one. */
export const scratchFiles = (scratch) => ({ sidecar: join(scratch, 'bare-sidecar.mjs'), pearRuntime: join(scratch, 'pear-runtime.mjs'), pearRun: join(scratch, 'pear-run.mjs'), childProcess: join(scratch, 'child-process.js'), server: join(scratch, 'server.mjs') })

/** Writes them: with `data` of a build, or with none where no build has written one yet. */
export function writeScratch (scratch, data) {
  const files = scratchFiles(scratch)
  mkdirSync(scratch, { recursive: true })
  writeFileSync(files.pearRuntime, pearRuntimeText(scratch))
  writeFileSync(files.pearRun, pearRunText(scratch))
  for (const [file, text] of [[files.sidecar, sidecarText], [files.childProcess, childProcessText], [files.server, serverText]]) {
    if (data !== undefined || !existsSync(file)) writeFileSync(file, text(scratch, data ?? null))
  }
  return files
}
