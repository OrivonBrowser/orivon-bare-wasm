#!/usr/bin/env node
// lay-modules.mjs <folder> <package>...: copies the packages, and all they depend on, from src/ into <folder>/node_modules, so that a script in
// <folder> can require() them. An add-on there is the version that is linked into the program.
import { cpSync, existsSync, readFileSync, realpathSync } from 'node:fs'
import { dirname, join } from 'node:path'
import { fileURLToPath } from 'node:url'

const src = realpathSync(fileURLToPath(new URL('../src', import.meta.url)))
const [folder, ...names] = process.argv.slice(2)
if (names.length === 0) { console.error('usage: lay-modules.mjs <folder> <package>...'); process.exit(64) }

function find (name, from) {
  for (let at = from; ; at = dirname(at)) {
    const found = join(at, 'node_modules', name)
    if (existsSync(join(found, 'package.json'))) return realpathSync(found)
    if (at === dirname(at)) return null
  }
}

const laid = new Set()
function lay (name, from, optional) {
  if (laid.has(name)) return
  const source = find(name, from)
  if (source === null) {
    if (optional) return
    throw new Error(`${name} is not in src/, and ${from} needs it`)
  }
  laid.add(name)
  cpSync(source, join(folder, 'node_modules', name), { recursive: true, filter: (path) => !/\/(\.git|node_modules|build|prebuilds)$/.test(path.slice(source.length)) })
  const { dependencies = {}, optionalDependencies = {}, peerDependencies = {}, peerDependenciesMeta = {} } = JSON.parse(readFileSync(join(source, 'package.json'), 'utf8'))
  for (const next of Object.keys(dependencies)) lay(next, source, false)
  for (const next of Object.keys(optionalDependencies)) lay(next, source, true)
  for (const next of Object.keys(peerDependencies)) lay(next, source, peerDependenciesMeta[next]?.optional === true)
}
for (const name of names) lay(name, src, false)
console.log(`laid ${laid.size}: ${[...laid].join(' ')}`)
