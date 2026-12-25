// @ts-check
// The two modules that stand in for `bare-sidecar` and `pear-runtime`, written into the plugin's scratch folder: they hand the
// runtime the data of the build, so the page fetches nothing to learn it. No path of this machine is in them.
import { existsSync, mkdirSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'
import { NAME } from './words.js'

const sidecarText = (data) => `import { sidecarFor } from '${NAME}/runtime/sidecar.js'
export default sidecarFor(${JSON.stringify(data)})
`
const PEAR_RUNTIME = `import Sidecar from './bare-sidecar.mjs'
import { pearRuntimeFor } from '${NAME}/runtime/pear-runtime.js'
const PearRuntime = pearRuntimeFor(Sidecar)
export default PearRuntime
export { PearRuntime }
`

/** The paths of the two modules in `scratch`. */
export const scratchFiles = (scratch) => ({ sidecar: join(scratch, 'bare-sidecar.mjs'), pearRuntime: join(scratch, 'pear-runtime.mjs') })

/** Writes them: with `data` of a build, or with none where no build has written one yet. */
export function writeScratch (scratch, data) {
  const files = scratchFiles(scratch)
  mkdirSync(scratch, { recursive: true })
  writeFileSync(files.pearRuntime, PEAR_RUNTIME)
  if (data !== undefined || !existsSync(files.sidecar)) writeFileSync(files.sidecar, sidecarText(data ?? null))
  return files
}
