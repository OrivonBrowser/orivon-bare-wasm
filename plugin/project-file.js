// @ts-check
// orivon.json as the developer wrote it: read for what the SDK does not hand a plugin.
import { readFileSync } from 'node:fs'
import { join } from 'node:path'
import { isFields } from './findings.js'
import { PROJECT_FILE } from './words.js'

/** Its members; none where it cannot be read, which the SDK says itself. */
export function readProjectFile (dir) {
  try {
    const read = JSON.parse(readFileSync(join(dir, PROJECT_FILE), 'utf8'))
    return isFields(read) ? read : {}
  } catch {
    return {}
  }
}
