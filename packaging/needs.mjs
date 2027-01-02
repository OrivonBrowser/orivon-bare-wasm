#!/usr/bin/env node
// needs.mjs [--packages <folder>] [--out <folder>]: lays out, as <out>/<scope__name>/ (build/needs-package), the JavaScript that the packages linked into the program
// (<packages>, build/program/packages) depend on and that is no linked package itself. A site's build that takes a linked package for an app that has another
// version of it takes these with it, where the app has none that fits (plugin/linked.js). Each comes from npm at the version and hash of needs/package-lock.json,
// as it is published but for prebuilds, tests and types. THIRD-PARTY-NOTICES in <out> has their licences.
// After a change of a linked version it may stop at a range: change needs/package.json, then `npm install --package-lock-only` beside it.
import { execFileSync } from 'node:child_process'
import { createHash } from 'node:crypto'
import { cpSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, renameSync, rmSync, writeFileSync } from 'node:fs'
import { dirname, join, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'
import { parseArgs } from 'node:util'
import semver from 'bare-semver'
import { gatherFolder } from './notices.mjs'

const root = fileURLToPath(new URL('../', import.meta.url))
const { values } = parseArgs({ options: { packages: { type: 'string' }, out: { type: 'string' } } })
const packages = resolve(values.packages ?? join(root, 'build/program/packages'))
const out = resolve(values.out ?? join(root, 'build/needs-package'))
const read = (folder) => JSON.parse(readFileSync(join(folder, 'package.json'), 'utf8'))
const LEFT = /^(prebuilds|tests?|examples?)\/|^test\.[cm]?js$|\.d\.[cm]?ts$/

const lock = JSON.parse(readFileSync(join(root, 'packaging/needs/package-lock.json'), 'utf8')).packages
const linked = new Map(readdirSync(packages).map((folder) => { const fields = read(join(packages, folder)); return [fields.name, fields] }))
const problems = []
const taken = new Map()

/** The package `name` from npm, checked and unpacked. */
async function take (name) {
  const pinned = lock[`node_modules/${name}`]
  if (pinned === undefined) { problems.push(`needs/package-lock.json has no ${name}`); return undefined }
  const answer = await fetch(pinned.resolved)
  if (!answer.ok) throw new Error(`${pinned.resolved} answered ${answer.status}`)
  const bytes = Buffer.from(await answer.arrayBuffer())
  const integrity = `sha512-${createHash('sha512').update(bytes).digest('base64')}`
  if (integrity !== pinned.integrity) throw new Error(`${pinned.resolved} is not the locked one: it is ${integrity}`)
  const folder = mkdtempSync(join(making, '.unpacked-'))
  execFileSync('tar', ['-xz', '-C', folder, '--strip-components=1'], { input: bytes })
  const to = join(making, name.replace(/^@/, '').replace('/', '__'))
  for (const path of readdirSync(folder, { recursive: true, withFileTypes: true }).filter((one) => one.isFile()).map((one) => join(one.parentPath, one.name).slice(folder.length + 1))) {
    if (LEFT.test(path)) continue
    mkdirSync(dirname(join(to, path)), { recursive: true })
    cpSync(join(folder, path), join(to, path))
  }
  rmSync(folder, { recursive: true })
  const fields = read(to)
  if (fields.addon === true) problems.push(`${name}@${fields.version} is an add-on and is not linked into the program`)
  return fields
}

const making = `${out}.new`
rmSync(making, { recursive: true, force: true })
mkdirSync(making, { recursive: true })
const queue = [...linked.values()]
for (const asking of queue) {
  for (const [name, range] of Object.entries({ ...asking.dependencies, ...asking.optionalDependencies })) {
    const first = !linked.has(name) && !taken.has(name)
    if (first) taken.set(name, await take(name))
    const found = linked.get(name) ?? taken.get(name)
    if (found === undefined) continue
    if (!semver.satisfies(found.version, range)) problems.push(`${asking.name}@${asking.version} asks for ${name} ${range}, and this has ${found.version}`)
    if (first) queue.push(found)
  }
}

/** Each licence text, and the packages it stands in. */
const texts = new Map()
for (const [name, fields] of [...taken].filter(([, one]) => one !== undefined).sort(([a], [b]) => (a < b ? -1 : 1))) {
  const part = gatherFolder(name, join(making, name.replace(/^@/, '').replace('/', '__')), undefined, false, problems)
  for (const { text } of [...part?.texts ?? [], ...part?.notices ?? []]) texts.set(text, [...(texts.get(text) ?? []), `${name}@${fields.version}`])
}
if (problems.length > 0) { console.error(`needs.mjs:\n  ${[...new Set(problems)].join('\n  ')}`); process.exit(1) }
writeFileSync(join(making, 'THIRD-PARTY-NOTICES'), `# JavaScript the linked add-ons depend on

needs/ holds the packages below as their authors published them, without prebuilds, tests and types. Each keeps its own licence.

${[...texts].map(([text, names]) => `## ${names.map((one) => `JavaScript package ${one}`).join('\n## ')}\n\n${text}\n`).join('\n')}`)
rmSync(out, { recursive: true, force: true })
renameSync(making, out)
console.log(`${out}: ${taken.size} packages for the ${linked.size} linked ones`)
