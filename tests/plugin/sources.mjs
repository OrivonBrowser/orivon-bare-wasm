// The `sources()` of a `PluginApp` as orivon-sdk answers it, near enough to try the finder on a folder.
import { readFileSync, readdirSync } from 'node:fs'
import { isAbsolute, join, posix } from 'node:path'
import { maskCode } from '../../plugin/code.js'
import { isFile } from '../../plugin/workers.js'

const SOURCE = /\.(js|cjs|mjs|jsx|ts|cts|mts|tsx)$/
const SKIPPED = /^(node_modules|dist|dist-orivon|out|build)$/
const LOAD = /(?:\brequire(?:\.addon)?\s*\(|\bimport\s*\(|\bfrom|\bimport)\s*"(\d+)"/g
const EXTENSIONS = ['', '.js', '.cjs', '.mjs', '.ts', '.tsx', '.jsx', '/index.js', '/index.ts']

export function sourcesOf (dir, from = '') {
  return readdirSync(join(dir, from), { withFileTypes: true }).flatMap((entry) => {
    const path = `${from}${entry.name}`
    if (entry.name.startsWith('.')) return []
    if (entry.isDirectory()) return SKIPPED.test(entry.name) ? [] : sourcesOf(dir, `${path}/`)
    if (!entry.isFile() || !SOURCE.test(entry.name)) return []
    const text = readFileSync(join(dir, path), 'utf8')
    const { code, strings } = maskCode(text)
    const loads = [...code.matchAll(LOAD)].map((match) => {
      const specifier = strings[Number(match[1])]
      const line = code.slice(0, match.index).split('\n').length
      const base = posix.join(posix.dirname(path), specifier)
      const file = specifier.startsWith('.') && !isAbsolute(specifier) && !base.startsWith('..') ? EXTENSIONS.map((one) => `${base}${one}`).find((one) => isFile(join(dir, one))) : undefined
      return file === undefined ? { specifier, line } : { specifier, line, file }
    })
    return [{ path, text, loads }]
  })
}
