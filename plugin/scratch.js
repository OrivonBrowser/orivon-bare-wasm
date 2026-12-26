// @ts-check
// The modules the page's bundle takes from the plugin's scratch folder: the ones that stand in for `bare-sidecar` and
// `pear-runtime`, and the one that starts a server. They hand the runtime the data of the build, so the page fetches nothing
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

/** The paths of the modules in `scratch`. */
export const scratchFiles = (scratch) => ({ sidecar: join(scratch, 'bare-sidecar.mjs'), pearRuntime: join(scratch, 'pear-runtime.mjs'), server: join(scratch, 'server.mjs') })

/** Writes them: with `data` of a build, or with none where no build has written one yet. */
export function writeScratch (scratch, data) {
  const files = scratchFiles(scratch)
  mkdirSync(scratch, { recursive: true })
  writeFileSync(files.pearRuntime, pearRuntimeText(scratch))
  for (const [file, text] of [[files.sidecar, sidecarText], [files.server, serverText]]) {
    if (data !== undefined || !existsSync(file)) writeFileSync(file, text(scratch, data ?? null))
  }
  return files
}
