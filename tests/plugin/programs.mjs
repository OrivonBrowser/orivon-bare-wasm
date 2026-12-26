// A made-up program with `linked.json` and `packages/` beside it, as the plugin reads one.
import { createHash } from 'node:crypto'
import { join } from 'node:path'
import { folder, write } from './support.mjs'

export const WASM = Buffer.from([0, 97, 115, 109, 1, 0, 0, 0])
export const sha256 = (bytes) => createHash('sha256').update(bytes).digest('hex')

/** A folder with a placeholder program and `linked.json` beside it; the environment that names it. */
export function program (linked = ['udx@1.0.0'], { sha, bare, files = {} } = {}) {
  const dir = folder({ 'linked.json': JSON.stringify({ sha256: sha ?? sha256(WASM), linked, ...(bare === undefined ? {} : { bare }) }), 'THIRD-PARTY-NOTICES': 'notices\n', ...files })
  write(dir, { 'bare.wasm': WASM })
  return { ORIVON_BARE_PROGRAM: join(dir, 'bare.wasm') }
}
