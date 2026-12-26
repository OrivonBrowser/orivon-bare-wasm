// @ts-check
// One bundle for each worker, made by `bare-pack` with every import resolved as Bare resolves it. An add-on is not in a
// bundle: it must be linked into the program at the version the bundle holds the JavaScript of (`linked.js`), and is then
// loaded as `builtin:<name>@<version>`. One the program holds in another version that does not fit stops the bundle, with its
// name and who asks for it. One it holds in no version is left for Bare to refuse where the code loads it, and is a warning.
import { existsSync } from 'node:fs'
import { dirname, isAbsolute, join, relative, sep } from 'node:path'
import { fileURLToPath, pathToFileURL } from 'node:url'
import pack from 'bare-pack'
import traverse from 'bare-module-traverse'
import { isFields, problem, warning } from './findings.js'
import { packFor } from './packs.js'
import { addonName, linkedSources, linkedVersions, packageFields, rangeRefusing, sameMajor } from './linked.js'
import * as words from './words.js'

/** The host the program is built for: one Bare does not know, so no prebuild of any system is taken. */
const HOST = 'wasix-wasm32'

const posix = (path) => path.split(sep).join('/')

/** Whether `path` is inside the folder `dir`, and not the folder itself. */
const isBelow = (dir, path) => {
  const from = relative(dir, path)
  return from !== '' && from !== '..' && !from.startsWith(`..${sep}`) && !isAbsolute(from)
}

/** The package a specifier names, or undefined for what is no package: a scheme such as `node:` or `bare:`, or a path. */
function packageOf (specifier) {
  if (/^[a-z][a-z0-9+.-]*:/i.test(specifier)) return undefined
  const [first, second] = specifier.split('/')
  if (first === undefined || first === '') return undefined
  if (!first.startsWith('@')) return first
  return first.length > 1 && second !== undefined && second !== '' ? `${first}/${second}` : undefined
}

/** The folder of the package `file` stands in: the nearest above it that holds a package.json. */
function packageDir (file) {
  let dir = dirname(file)
  while (!existsSync(join(dir, 'package.json')) && dirname(dir) !== dir) dir = dirname(dir)
  return dir
}

function manifestOf (dir) {
  const manifest = packageFields(dir)
  const field = (key) => (typeof manifest[key] === 'string' ? manifest[key] : '')
  return { name: field('name'), version: field('version') }
}

/** Each place an import of the bundle leads, through the conditions a resolution is written under. */
function resolutionsOf (resolutions) {
  const found = []
  const visit = (importer, specifier, value, addon) => {
    if (typeof value === 'string') found.push({ importer, specifier, target: value, addon })
    else if (isFields(value)) for (const [condition, inner] of Object.entries(value)) visit(importer, specifier, inner, addon || condition === 'addon')
  }
  for (const [file, imports] of Object.entries(resolutions)) {
    if (isFields(imports)) for (const [specifier, value] of Object.entries(imports)) visit(fileURLToPath(file), specifier, value, false)
  }
  return found
}

/** The packages, or the project's own files, that import something of the package at `from` from outside it. */
function askersOf (dir, from, all) {
  const askers = new Set()
  for (const { importer, target } of all) {
    if (!target.startsWith('file:') || !isBelow(from, fileURLToPath(target)) || isBelow(from, importer)) continue
    const asking = packageDir(importer)
    askers.add(asking === dir ? posix(relative(dir, importer)) : manifestOf(asking).name)
  }
  return [...askers].sort()
}

/** What in a bundle the program cannot load: an add-on that does not fit is a problem and one it does not hold a warning, a module nobody installed either. */
function missingIn (dir, linked, all, name) {
  const found = new Map()
  /** `held`: the versions of the add-on the program holds, none of them of the major asked for. */
  const unheld = (from, asked, held) => {
    const { version } = asked
    const askers = askersOf(dir, from, all)
    found.set(`${asked.name}@${version}`, held.length === 0
      ? warning(where(from), words.addonAbsent(asked.name, version, askers, packFor(asked.name, name)))
      : problem(where(from), words.addonMissing(asked.name, version, askers, held.map((other) => `${addonName(asked.name)}@${other}`))))
  }
  const where = (folder) => posix(relative(dir, join(folder, 'package.json')))
  for (const one of all) {
    const deferred = one.target.startsWith('deferred:')
    if (one.addon && !one.target.startsWith('builtin:')) {
      const from = deferred ? packageDir(one.importer) : packageDir(fileURLToPath(one.target))
      const asked = manifestOf(from)
      const { name, version } = asked
      const held = linkedVersions(linked, addonName(name))
      const close = held.find((other) => sameMajor(other, version))
      if (close === undefined) unheld(from, asked, held)
      else found.set(`${name}@${version}`, problem(where(from), words.addonVersion(name, version, askersOf(dir, from, all), close)))
    } else if (deferred) {
      const importer = posix(relative(dir, one.importer))
      const own = !importer.split('/').includes('node_modules') && isBelow(dir, one.importer)
      const file = /^[./]/.test(one.specifier)
      const name = file ? one.specifier : packageOf(one.specifier) ?? one.specifier
      const what = !own ? words.packageNeeds(manifestOf(packageDir(one.importer)).name, name) : file ? words.importMissing(name) : words.packageMissing(name)
      found.set(`${importer} ${one.specifier}`, own ? problem(importer, what) : warning(importer, what))
    }
  }
  // A package that loads its add-on through a helper (`require-addon`) is not traced, and would only fail in the tab.
  for (const { target } of all) {
    if (!target.startsWith('file:')) continue
    const from = packageDir(fileURLToPath(target))
    if (from === dir) continue
    const asked = manifestOf(from)
    const held = linkedVersions(linked, addonName(asked.name))
    if (packageFields(from).addon !== true || held.some((other) => sameMajor(other, asked.version))) continue
    unheld(from, asked, held)
  }
  return [...found.values()]
}

/** A warning for each dependent of a package taken from the program's `packages/` whose range leaves the linked version out. */
function rangesIn (dir, replaced, all) {
  const found = []
  for (const [from, { name, linked }] of replaced) {
    const dependents = new Set(all.filter((one) => one.target.startsWith('file:') && isBelow(from, fileURLToPath(one.target)) && !isBelow(from, one.importer)).map((one) => packageDir(one.importer)))
    for (const dependent of dependents) {
      const range = rangeRefusing(dependent, name, linked)
      if (range !== undefined) found.push(warning(posix(relative(dir, join(dependent, 'package.json'))), words.addonRange(manifestOf(dependent).name, name, range, linked)))
    }
  }
  return found
}

/**
 * The bundle of one entry of the project at `dir`, with the findings of what it could not hold; no bytes where one of them
 * is a problem. `replaced` lists the packages taken from the program's `packages/`; `name` is the plugin's, and `links` those of `linked.js`.
 * @returns {Promise<{ bytes?: Buffer, findings: object[], replaced?: { name: string, installed: string, linked: string }[] }>}
 */
export async function bundleOf (dir, entry, program, name = words.NAME, links = {}) {
  const sources = linkedSources(program.linked, program.packages, join(dir, 'node_modules'), links)
  try {
    const made = await pack(
      pathToFileURL(join(dir, entry)),
      { resolve: traverse.resolve.bare, hosts: [HOST], builtins: program.linked.map((addon) => ({ addon })), deferUnresolved: true },
      sources.readModule, sources.listPrefix, sources.resolveModule
    )
    const all = resolutionsOf(made.resolutions)
    const findings = [...missingIn(dir, program.linked, all, name), ...rangesIn(dir, sources.replaced, all)]
    if (findings.some((one) => one.level === 'problem')) return { findings }
    // The keys are made relative here: to the project, or to the folder above it that holds a hoisted package.
    const root = pack.root(Object.keys(made.files), pathToFileURL(`${dir}${sep}`))
    return { bytes: made.unmount(root).toBuffer(), findings, replaced: [...sources.replaced.values()] }
  } catch (error) {
    return { findings: [problem(entry, words.traceFailed(error.message))] }
  }
}
