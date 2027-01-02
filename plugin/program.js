// @ts-check
// The program the workers run in (`bare.wasm`): the package's own, or the file `ORIVON_BARE_PROGRAM` names for who builds the
// program. It is read with `linked.json` beside it, which holds its sha256, the add-ons linked into it and the runtime's
// version; a program whose bytes do not have that hash is refused.
import { createHash } from 'node:crypto'
import { existsSync, readFileSync } from 'node:fs'
import { dirname, join, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'
import { isFields, problem } from './findings.js'
import * as words from './words.js'

/** A WebAssembly module starts with these eight bytes. */
const MAGIC = Buffer.from([0, 97, 115, 109, 1, 0, 0, 0])
const ADDON = /^[^@\s]+@[^@\s]+$/
const OWN = fileURLToPath(new URL('../bare.wasm', import.meta.url))

/**
 * The program, or the findings that say why there is none to serve. `bytes` are the ones that were hashed. `packages` is the
 * folder that holds each linked package's published files, `<scope__name>/`, `needs` the one of what they depend on, the program's or this package's own, and
 * `notices` the licences; none need exist.
 * A relative `ORIVON_BARE_PROGRAM` is read from the working folder.
 */
export function findProgram (env, own = OWN) {
  const set = env[words.PROGRAM_ENV]
  const path = set === undefined || set === '' ? own : resolve(set)
  const beside = join(dirname(path), 'linked.json')
  let bytes
  let listed
  try {
    bytes = readFileSync(path)
  } catch (error) {
    return { findings: [problem(path, words.programUnreadable(error.message))] }
  }
  try {
    listed = JSON.parse(readFileSync(beside, 'utf8'))
  } catch (error) {
    return { findings: [problem(beside, words.programUnreadable(error.message))] }
  }
  if (!isFields(listed) || typeof listed.sha256 !== 'string' || !Array.isArray(listed.linked) || !listed.linked.every((one) => typeof one === 'string' && ADDON.test(one)) || !['string', 'undefined'].includes(typeof listed.bare)) {
    return { findings: [problem(beside, words.linkedShape)] }
  }
  const sha256 = createHash('sha256').update(bytes).digest('hex')
  if (sha256 !== listed.sha256) return { findings: [problem(path, words.programHash(sha256, listed.sha256))] }
  if (!bytes.subarray(0, MAGIC.length).equals(MAGIC)) return { findings: [problem(path, words.programNotWasm)] }
  const notices = join(dirname(path), 'THIRD-PARTY-NOTICES')
  const needs = [join(dirname(path), 'needs'), join(dirname(OWN), 'needs')].find((folder) => existsSync(folder))
  const program = { bytes, sha256, linked: listed.linked, packages: join(dirname(path), 'packages'), needs, bare: listed.bare, notices: existsSync(notices) ? notices : undefined }
  return { program, findings: [] }
}
