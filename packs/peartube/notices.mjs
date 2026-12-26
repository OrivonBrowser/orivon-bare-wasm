#!/usr/bin/env node
// notices.mjs <metadata.json>... -- <archive.a>...: every crate that has an object in one of the archives, by the licence `cargo metadata` knows,
// with the licence texts its folder holds. A crate without a licence or without metadata ends it with an error.
import { execFileSync } from 'node:child_process'
import { readdirSync, readFileSync } from 'node:fs'
import { dirname, join } from 'node:path'

const args = process.argv.slice(2)
const split = args.indexOf('--')
const plain = (name) => name.replaceAll('-', '_')

const known = new Map()
for (const file of args.slice(0, split)) {
  for (const pack of JSON.parse(readFileSync(file, 'utf8')).packages) {
    for (const target of pack.targets) {
      if (!target.kind.some((kind) => /lib$/.test(kind))) continue
      // Two versions of one crate share a name: both are listed.
      const list = known.get(plain(target.name)) ?? []
      if (!list.some((one) => one.version === pack.version)) known.set(plain(target.name), [...list, pack])
    }
  }
}

const linked = new Set()
for (const archive of args.slice(split + 1)) {
  for (const member of execFileSync('llvm-ar', ['t', archive], { encoding: 'utf8', maxBuffer: 1 << 26 }).split('\n')) {
    const crate = /^([A-Za-z0-9_]+)-[0-9a-f]{16}[.]/.exec(member)
    if (crate !== null) linked.add(crate[1])
  }
}

const found = [...linked].sort().flatMap((name) => {
  const list = known.get(name)
  if (list === undefined) throw new Error(`notices.mjs: cargo knows no crate named ${name}`)
  return list
})
const texts = new Map()
console.log('Rust crates linked into the pack\'s program, each under its own licence.\n')
for (const pack of found) {
  const folder = dirname(pack.manifest_path)
  // std's own crates name no licence of their own: they are The Rust Project's.
  const licence = pack.license ?? (folder.includes('/lib/rustlib/src/rust/library/') ? 'MIT OR Apache-2.0' : pack.license_file)
  if (!licence) throw new Error(`notices.mjs: ${pack.name} ${pack.version} names no licence`)
  console.log(`${pack.name} ${pack.version}: ${licence}`)
  for (const file of readdirSync(folder).filter((one) => /^(licen[cs]e|copying|notice|unlicense)/i.test(one)).sort()) {
    let text
    try { text = readFileSync(join(folder, file), 'utf8').trim() } catch { continue }
    texts.set(text, [...(texts.get(text) ?? []), `${pack.name} ${pack.version} (${file})`])
  }
}
for (const [text, of] of texts) console.log(`\n${'-'.repeat(78)}\n${of.join('\n')}\n\n${text}`)
