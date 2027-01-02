#!/usr/bin/env node
// binding-calls.mjs <package> <other>: ends with 1, naming each, where the JavaScript of one package calls something of its binding that the other's does not call with the same text.
import { readFileSync, readdirSync } from 'node:fs'
import { join } from 'node:path'

const LEFT = /^(node_modules|prebuilds|tests?|examples?)\/|^test\.[cm]?js$/

/** Each member of the binding a package reads, with the arguments of every call of it. */
function callsOf (folder) {
  const found = new Map()
  for (const file of readdirSync(folder, { recursive: true }).filter((path) => /\.[cm]?js$/.test(path) && !LEFT.test(path))) {
    const text = readFileSync(join(folder, file), 'utf8')
    for (const match of text.matchAll(/\bbinding\.(\w+)(\s*\()?/g)) {
      let end = match.index + match[0].length
      const from = end
      for (let depth = match[2] === undefined ? 0 : 1; depth > 0; end++) depth += '([{'.includes(text[end]) ? 1 : ')]}'.includes(text[end]) ? -1 : 0
      const call = match[2] === undefined ? '' : `(${text.slice(from, end - 1).replace(/\s+/g, ' ').trim()})`
      found.set(match[1], [...new Set([...(found.get(match[1]) ?? []), call])].sort())
    }
  }
  return found
}

const [one, other] = process.argv.slice(2).map(callsOf)
const wrong = [...one].filter(([name, calls]) => calls.join() !== other.get(name)?.join())
for (const [name, calls] of wrong) console.log(`${name}: ${calls.join(' ')} and ${other.get(name)?.join(' ') ?? 'nothing'}`)
process.exit(one.size === 0 || wrong.length > 0 ? 1 : 0)
