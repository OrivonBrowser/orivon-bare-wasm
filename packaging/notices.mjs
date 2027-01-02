// notices.mjs: the text of THIRD-PARTY-NOTICES, gathered from the sources a program was built from. It throws, naming what is wrong, for a part with no licence
// text, a text it does not know, a licence the program may not ship, a source that is not at its pinned commit and a bundled package it cannot find.
import { existsSync, readdirSync, readFileSync, statSync } from 'node:fs'
import { join, relative, sep } from 'node:path'
import { readPack } from '../scripts/more.mjs'

const LICENCE_NAME = /^(licen[cs]es?|copying|copyright)([._-][^/]*)?$/i
const NOTICE_NAME = /^notice([._-][^/]*)?$/i
const SOURCE_NAME = /\.(c|cc|cpp|h|hh|hpp|inc|s|S|asm|js|cjs|mjs)$/
const TEST_NAME = /(_test\.[a-z]+$|^test[._-])/
const SKIPPED_FOLDERS = new Set(['.git', 'node_modules', 'test', 'tests', 'testdata', 'fuzz', 'fuzzing', 'bench', 'benchmark', 'benchmarks', 'doc', 'docs', 'example', 'examples', 'prebuilds'])

const ALLOWED = [
  ['Unicode-3.0', /UNICODE LICENSE V3/],
  ['Apache-2.0', /Apache License[\s,]+Version 2\.0|Licensed under the Apache License/i],
  ['MIT', /Permission is hereby granted, free of charge/i],
  ['ISC', /Permission to use, copy, modify, and(\/or)? distribute|\bISC License\b/i],
  ['BSD', /Redistribution and use in source and binary forms/i],
  ['libpng-2.0', /PNG Reference Library License version 2/],
  ['Zlib', /provided\s+['"]as-is['"]/i],
  ['CC0-1.0', /\bCC0\b|Creative Commons Zero/]
]
// What asks for source, or forbids a use: none of it may be in the program.
const FORBIDDEN = [
  ['GPL, LGPL or AGPL', /GNU\s+(AFFERO\s+|LESSER\s+|LIBRARY\s+)?GENERAL\s+PUBLIC\s+LICENSE\s+Version|under the terms of the GNU/i],
  ['MPL', /Mozilla Public License/i], ['EPL', /Eclipse Public License/i], ['CDDL', /Common Development and Distribution/i],
  ['BUSL', /Business Source License/i], ['SSPL', /Server Side Public License/i], ['Creative Commons Attribution', /Creative Commons Attribution/i]
]
const ALLOWED_SPDX = /^(MIT|MIT-0|ISC|Zlib|0BSD|CC0-1\.0|BSD-[0-9]-Clause(-[A-Za-z]+)?|Apache-2\.0( WITH LLVM-exception)?|Unicode-3\.0|libpng-2\.0)$/

export function classify (text) {
  const flat = text.replace(/^[ \t]*(\*|\/\/|#)/gm, '').replace(/\s+/g, ' ')
  const bad = FORBIDDEN.find(([, pattern]) => pattern.test(flat))
  return { licences: ALLOWED.filter(([, pattern]) => pattern.test(flat)).map(([name]) => name), forbidden: bad?.[0] }
}

/** Every file below `root`, by its path from it with `/`, leaving out tests, documentation and `folders`. */
function walk (root, folders, at = '') {
  const found = []
  for (const entry of readdirSync(join(root, at), { withFileTypes: true })) {
    const path = at === '' ? entry.name : `${at}/${entry.name}`
    if (entry.isDirectory()) {
      if (!SKIPPED_FOLDERS.has(entry.name) && !folders.includes(path)) found.push(...walk(root, folders, path))
    } else if (entry.isFile()) found.push(path)
  }
  return found.sort()
}

const read = (path) => readFileSync(path, 'utf8').replace(/\r\n/g, '\n').replace(/[ \t]+$/gm, '').trim()

/** The comments of a source that name an owner or give terms, without their comment marks. */
function commentsWithTerms (text) {
  const blocks = text.match(/\/\*[\s\S]*?\*\/|(^[ \t]*\/\/.*(\n|$))+/gm) ?? []
  return blocks
    .filter((block) => /copyright\s*(\(c\)|\u00a9|[0-9]{4}|by\b)|SPDX-License-Identifier|Redistribution and use|Permission is hereby granted|Permission to use, copy/i.test(block))
    .map((block) => block.replace(/^\s*\/\*+|\*+\/\s*$/g, '').split('\n').map((line) => line.replace(/^\s*(\*|\/\/+) ?/, '').trimEnd()).join('\n').trim())
}

/** The same terms once, under every copyright line that stands over them. */
function grouped (blocks) {
  const groups = new Map()
  for (const block of blocks) {
    const owners = []
    const terms = []
    for (const line of block.split('\n')) (/^\W*(SPDX-FileCopyrightText:\s*)?copyright\b.*([0-9]{4}|\(c\)|\u00a9)/i.test(line.trim()) ? owners : terms).push(line.trim())
    // A header that gives no terms of its own describes its file: only its owners matter, the part's licence text says the rest.
    const said = terms.join('\n').replace(/\n{3,}/g, '\n\n').trim()
    const gives = classify(said).licences.length > 0 || /permission is|redistribut|may (not )?be used/i.test(said)
    const key = gives ? said.replace(/\s+/g, ' ') : ''
    const group = groups.get(key) ?? { owners: new Set(), terms: gives ? said : '' }
    owners.forEach((owner) => group.owners.add(owner))
    groups.set(key, group)
  }
  return [...groups.values()].filter((group) => group.owners.size > 0 || group.terms !== '')
}

/** One part that has sources: its licence files, its NOTICE files and what its sources say of themselves. */
export function gatherFolder (name, folder, rules, dual, problems, dedicated) {
  if (!existsSync(folder)) {
    problems.push(`${name}: no sources at ${folder}`)
    return undefined
  }
  const out = rules?.files ?? []
  const part = { texts: [], notices: [], licences: new Set(), comments: [] }
  const found = walk(folder, rules?.folders ?? [])
  for (const path of found) {
    const base = path.slice(path.lastIndexOf('/') + 1)
    if (out.includes(path)) continue
    if (NOTICE_NAME.test(base)) part.notices.push({ path, text: read(join(folder, path)) })
    else if (LICENCE_NAME.test(base) && !SOURCE_NAME.test(base)) {
      const text = read(join(folder, path))
      const { licences, forbidden } = classify(text)
      if (forbidden !== undefined) problems.push(`${name}: ${path} is ${forbidden}, which the program may not ship`)
      else if (licences.length === 0) problems.push(`${name}: ${path} is a licence text this script does not know`)
      licences.forEach((one) => part.licences.add(one))
      part.texts.push({ path, text })
    }
  }
  if (dedicated !== undefined) {
    // In the public domain, so with no licence file: a source of it says so, and is asked each time.
    const source = join(folder, dedicated.file)
    const said = existsSync(source) ? readFileSync(source, 'utf8').match(/\/\*[\s\S]*?\*\//g)?.find((block) => block.includes(dedicated.says)) : undefined
    if (said === undefined) problems.push(`${name}: ${dedicated.file} no longer says "${dedicated.says}"`)
    else {
      part.licences.add('public domain')
      part.texts.push({ path: dedicated.file, text: said.replace(/^\/\*+|\*+\/$/g, '').split('\n').map((line) => line.replace(/^\*\* ?/, '').trimEnd()).join('\n').trim() })
    }
  }
  if (!part.texts.some((one) => !one.path.includes('/'))) problems.push(`${name}: no licence text at its root`)
  const blocks = []
  for (const path of found) {
    const base = path.slice(path.lastIndexOf('/') + 1)
    if (!SOURCE_NAME.test(base) || TEST_NAME.test(base)) continue
    const text = readFileSync(join(folder, path), 'utf8')
    for (const [, id] of text.matchAll(/SPDX-License-Identifier:[ \t]*([^\n*]+)/g)) {
      const named = id.trim().replace(/^\(|\)$/g, '')
      if (!named.split(/ OR /).some((one) => ALLOWED_SPDX.test(one))) problems.push(`${name}: ${path} says ${named}, which the program may not ship`)
    }
    for (const block of commentsWithTerms(text)) {
      const { forbidden } = classify(block)
      if (forbidden !== undefined && !(dual && /Licensed under the Apache License/i.test(block))) problems.push(`${name}: ${path} is under ${forbidden}`)
      // A source offered under two licences is taken under Apache-2.0, whose text stands above.
      else blocks.push(forbidden === undefined ? block : block.slice(block.search(/^.*Licensed under the Apache License/mi)))
    }
  }
  part.comments = grouped(blocks)
  return part
}

/** The packages whose JavaScript is compiled into the program, by the paths the bundles hold: folders below src/. */
export function bundledPackages (wasm) {
  const text = wasm.toString('latin1')
  const folders = new Set()
  const name = '(?:@[a-z0-9-]+/)?[a-z0-9][a-z0-9._-]*'
  for (const [, prefix, chain] of text.matchAll(new RegExp(`(/bare(?:-[a-z0-9]+)*)?((?:/node_modules/${name})+)/package\\.json`, 'g'))) folders.add(`${prefix ?? ''}${chain}`.slice(1))
  const named = new Set([...text.matchAll(new RegExp(`/node_modules/(${name})/`, 'g'))].map((match) => match[1]))
  const missed = [...named].filter((one) => ![...folders].some((folder) => folder.endsWith(`node_modules/${one}`)))
  return { folders: [...folders].sort(), missed }
}

const patchesOf = (folder) => (existsSync(folder) ? readdirSync(folder).filter((file) => file.endsWith('.patch')).sort() : [])

/**
 * The notices of the program `dist/bare.wasm` built in `root` from `src`, with the add-ons of `linked` (`name@version`).
 * With `more`, those of a pack's program: its pins, its patches, its parts.json if it has one, and the notices of what its libraries.sh built.
 * Returns the text and a count of each kind of part.
 */
export function gatherNotices ({ root, src, wasm, linked, more, subset }) {
  const problems = []
  const pack = more === undefined ? undefined : readPack(root, more)
  const deps = pack?.deps ?? JSON.parse(readFileSync(join(root, 'deps.json'), 'utf8'))
  const rules = JSON.parse(readFileSync(join(root, 'packaging/parts.json'), 'utf8'))
  const patchFolder = (name) => pack?.patches(name) ?? join(root, 'patches', name)
  // A pack's own rules, in the shape of packaging/parts.json.
  if (more !== undefined && existsSync(join(more, 'parts.json'))) {
    const added = JSON.parse(readFileSync(join(more, 'parts.json'), 'utf8'))
    for (const key of ['notLinked', 'leftOut', 'publicDomain']) rules[key] = { ...rules[key], ...added[key] }
    rules.takenUnderApache = [...rules.takenUnderApache, ...added.takenUnderApache ?? []]
    // What the pack builds that a program with only some of its add-ons does not link.
    rules.notLinked = { ...rules.notLinked, ...added.without?.[subset] }
  }
  const texts = []
  const ids = new Map()
  const textId = (text) => {
    const key = text.replace(/\s+/g, ' ')
    if (!ids.has(key)) ids.set(key, texts.push(text))
    return `T${ids.get(key)}`
  }
  const sections = []
  let lesser = false

  function section (title, facts, part, patches) {
    const lines = [`## ${title}`, '', ...facts]
    if (part !== undefined) {
      if (part.licences.size > 0) lines.push(`Licences: ${[...part.licences].sort().join(', ')}`)
      lines.push(...part.texts.map((one) => `Licence text ${textId(one.text)}: ${one.path}`))
      for (const notice of part.notices) lines.push('', `${notice.path}:`, '', notice.text)
    }
    if (patches.length > 0) lines.push('', 'Modified by this project. The changes, each a patch of this name:', ...patches.map((file) => `  ${file}`))
    for (const group of part?.comments ?? []) lines.push('', 'In its sources:', ...[...group.owners].sort().map((owner) => `  ${owner}`), ...(group.terms === '' ? [] : ['', group.terms]))
    sections.push(lines.join('\n'))
  }

  function sourced (name, dep) {
    const folder = join(src, name)
    const pinned = join(folder, '.git/pinned')
    const wanted = dep.commit ?? dep.sha256
    if (existsSync(pinned) && readFileSync(pinned, 'utf8').trim() !== wanted) problems.push(`${name}: its sources are not at ${wanted}, which deps.json pins`)
    if (!existsSync(pinned) && existsSync(folder)) problems.push(`${name}: ${folder} does not say which commit it is (scripts/fetch.mjs says)`)
    return gatherFolder(name, folder, rules.leftOut[name], rules.takenUnderApache.includes(name), problems, rules.publicDomain?.[name])
  }
  const facts = (dep) => dep.path !== undefined ? [`Source: ${dep.within} of the pack`] : [dep.url === undefined ? `Source: https://github.com/${dep.repo} at ${dep.commit} (${dep.ref})` : `Source: ${dep.url} (${dep.ref}), SHA-256 ${dep.sha256}`]

  const libraries = Object.entries(deps.libraries).filter(([name]) => !(name in rules.notLinked))
  for (const [name, dep] of libraries) {
    const patches = patchesOf(name === 'wasix-libc' ? join(root, 'libc/patches') : patchFolder(name))
    section(name, facts(dep), sourced(name, dep), patches)
  }

  for (const one of linked) {
    const at = one.lastIndexOf('@')
    const name = one.slice(0, at).replace('__', '/').replace(/^(?=.+\/)/, '@')
    const dep = deps.addons[name]
    if (dep === undefined) {
      problems.push(`${one} is linked in and deps.json does not have it`)
      continue
    }
    const manifest = join(src, name, 'package.json')
    const version = existsSync(manifest) ? JSON.parse(readFileSync(manifest, 'utf8')).version : undefined
    if (version !== one.slice(at + 1)) problems.push(`${one} is linked in and ${join(src, name)} is at ${version}`)
    section(`add-on ${one}`, facts(dep), sourced(name, dep), patchesOf(patchFolder(name)))
  }

  const sidecar = deps.libraries['bare-sidecar']
  if (sidecar === undefined) problems.push('deps.json no longer names bare-sidecar, whose runtime the program is')

  const { folders, missed } = bundledPackages(wasm)
  if (folders.length === 0) problems.push('no bundled package was found in the program: the way bundles name files has changed')
  for (const name of missed) problems.push(`the program holds files of ${name} and no package.json of it was found`)
  // One section for a package and version, however many places it is installed in.
  const bundled = new Map()
  for (const path of folders) {
    const folder = join(src, path)
    if (!existsSync(join(folder, 'package.json'))) {
      problems.push(`${path} is bundled in the program and is not installed below ${src}`)
      continue
    }
    const manifest = JSON.parse(readFileSync(join(folder, 'package.json'), 'utf8'))
    if (!ALLOWED_SPDX.test(String(manifest.license))) problems.push(`${path}: its package.json says ${manifest.license}, which the program may not ship`)
    const key = `${manifest.name}@${manifest.version}`
    const held = bundled.get(key) ?? { manifest, folder, paths: [] }
    held.paths.push(path)
    bundled.set(key, held)
  }
  for (const [key, { manifest, folder, paths }] of [...bundled].sort(([a], [b]) => (a < b ? -1 : 1))) {
    section(`JavaScript package ${key}`, [`Bundled from ${paths.join(', ')}`, `package.json says: ${manifest.license}`], gatherFolder(manifest.name, folder, undefined, false, problems), [])
  }

  for (const tool of rules.toolchain) {
    const path = join(root, 'packaging/texts', tool.text)
    if (!existsSync(path)) {
      problems.push(`${tool.name}: no licence text at ${path}`)
      continue
    }
    const text = read(path)
    const { licences, forbidden } = classify(text)
    if (forbidden !== undefined || licences.length === 0) problems.push(`${tool.name}: ${tool.text} is not a licence the program may ship`)
    section(tool.name, [tool.what], { licences: new Set(licences), texts: [{ path: tool.text, text }], notices: [], comments: [] }, [])
  }

  // What this project adds to the C library is its own, but for headers taken from elsewhere, which say so.
  const absent = Object.keys(rules.headersNotInProgram ?? {})
  const added = walk(join(root, 'libc/orivon'), [])
    .filter((path) => /\/(include|top|bottom)\//.test(path) && SOURCE_NAME.test(path) && !absent.some((folder) => path.startsWith(`${folder}/`)))
  const foreign = []
  for (const path of added) {
    for (const block of commentsWithTerms(readFileSync(join(root, 'libc/orivon', path), 'utf8'))) {
      const { forbidden } = classify(block)
      if (forbidden !== undefined) problems.push(`libc/orivon/${path} is under ${forbidden}`)
      else foreign.push(block)
    }
  }
  if (foreign.length > 0) section('Headers this project adds to the C library, taken from elsewhere', [], { licences: new Set(), texts: [], notices: [], comments: grouped(foreign) }, [])

  // What a pack's libraries.sh builds, CMake does not know of: the script writes what is in it, and whose.
  if (more !== undefined && existsSync(join(more, 'libraries.sh'))) {
    const path = join(more, 'dist', subset === undefined ? 'libraries-notices.txt' : `libraries-notices.${subset}.txt`)
    if (!existsSync(path)) problems.push(`libraries.sh wrote no ${path}: what it builds would be linked in without its licences`)
    else if (/GNU Lesser General Public License/.test(read(path))) lesser = true
    if (existsSync(path)) sections.push(`## What ${'libraries.sh'} of the pack built\n\n${read(path)}`)
  }

  if (problems.length > 0) throw new Error(`the notices cannot be made:\n  ${[...new Set(problems)].join('\n  ')}`)

  const leftOut = Object.entries(rules.leftOut).map(([name, rule]) => `  ${name}: ${[...rule.folders ?? [], ...rule.files ?? []].join(', ')} (${rule.why})`)
  const head = [
    'THIRD-PARTY NOTICES',
    '',
    'bare.wasm is one program that holds the parts below, and packages/ holds the JavaScript of the add-ons linked into it. Each part is under its own',
    'licence. A licence text that several parts share is printed once, at the end, and named T1, T2 and so on where a part is under it.',
    '',
    'What asks for more than keeping the notice:',
    '  Apache-2.0: pass on the text and each NOTICE file, and say which files were changed (the parts marked "Modified by this project").',
    '  Zlib: a changed source is marked as changed, and the origin is not misrepresented (zlib is modified here).',
    '  BSD with three clauses: no endorsement under the authors\' names.',
    lesser
      ? '  LGPL: the parts under it name their exact source, and the script that builds them. Anybody can change one and build the program again.'
      : 'No part asks for source to be given, and none forbids a use.',
    'Where a source offers a choice (RocksDB, and PerconaFT within it: GPL, AGPL or Apache-2.0),',
    'Apache-2.0 is taken.',
    '',
    'Left out of what follows, as none of it is in the program:',
    ...leftOut,
    ...Object.entries(rules.notLinked).map(([name, why]) => `  ${name}: ${why}`),
    ...Object.entries(rules.headersNotInProgram ?? {}).map(([folder, why]) => `  libc/orivon/${folder}: ${why}`)
  ].join('\n')
  const tail = texts.map((text, at) => `## T${at + 1}\n\n${text}`).join('\n\n')
  return {
    text: `${head}\n\n${sections.join('\n\n')}\n\n# Licence texts\n\n${tail}\n`,
    counts: { libraries: libraries.length, addons: linked.length, packages: bundled.size, toolchain: rules.toolchain.length, texts: texts.length }
  }
}
