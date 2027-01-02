// @ts-check
// One bundle for each worker, made by `bare-pack` with every import resolved as Bare resolves it. An add-on is not in a
// bundle: it must be linked into the program at the version the bundle holds the JavaScript of (`linked.js`), and is then
// loaded as `builtin:<name>@<version>`. What a worker here cannot have is a warning with who asks for it, and the worker runs as long as it does without: an
// add-on the program holds in no version is left for Bare to refuse where the code loads it, one of another major (`majors.js`) and a module a package keeps
// for other systems throw where they are used (`refused.js`).
import { existsSync } from 'node:fs'
import { dirname, isAbsolute, join, relative, sep } from 'node:path'
import { fileURLToPath, pathToFileURL } from 'node:url'
import pack from 'bare-pack'
import traverse from 'bare-module-traverse'
import lexer from 'bare-module-lexer'
import { PACKAGES as NETWORK } from './addresses.js'
import { asksInTry } from './code.js'
import { isFields, problem, warning } from './findings.js'
import { addonName, linkedSources, linkedVersions, rangeRefusing } from './linked.js'
import { soundOrVideo } from './media.js'
import { MAJORS, answersFor, ownOver, ownVersions, sameMajor } from './majors.js'
import { packFor } from './packs.js'
import { refusedText } from './refused.js'
import * as words from './words.js'

const { constants } = lexer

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

/** The packages of a bundle, the ones `sources` (`linked.js`) places among them: where each stands and what it says of itself. */
function packagesOf (sources) {
  const fieldsOf = sources.fieldsOf
  return {
    fieldsOf,
    /** The folder of the package `file` stands in: the nearest above it that holds a package.json. */
    folderOf (file) {
      let dir = dirname(file)
      while (!sources.placed.has(dir) && !existsSync(join(dir, 'package.json')) && dirname(dir) !== dir) dir = dirname(dir)
      return dir
    },
    manifestOf (dir) {
      const manifest = fieldsOf(dir)
      const field = (key) => (typeof manifest[key] === 'string' ? manifest[key] : '')
      return { name: field('name'), version: field('version') }
    }
  }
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
function askersOf (dir, from, all, packages) {
  const askers = new Set()
  for (const { importer, target } of all) {
    if (!target.startsWith('file:') || !isBelow(from, fileURLToPath(target)) || isBelow(from, importer)) continue
    const asking = packages.folderOf(importer)
    askers.add(asking === dir ? posix(relative(dir, importer)) : packages.manifestOf(asking).name)
  }
  return [...askers].sort()
}

/** The files outside the package `name` that load it. */
function importersOf (name, all, packages) {
  return all.filter((one) => one.target.startsWith('file:') && packages.manifestOf(packages.folderOf(fileURLToPath(one.target))).name === name && packages.manifestOf(packages.folderOf(one.importer)).name !== name).map((one) => one.importer)
}

/** Add-ons a program loads for a part of its work it may never come to, which would otherwise stop it as it starts: what the build says of each. */
const LATE = new Map([['bare-daemon', words.daemonAbsent]])

/**
 * What in a bundle the program cannot load. An add-on it does not hold is a warning, as is one of another major, and a module nobody installed a problem in the
 * project's own file; `unfit` lists, by folder, the packages that refuse where they are used and not where they are loaded: those of another major, and `LATE`, linked or not.
 */
function missingIn (dir, linked, all, packages, name, textOf, unused) {
  const found = new Map()
  const wanted = new Set()
  let video = false
  const unfit = new Set()
  const where = (folder) => posix(relative(dir, join(folder, 'package.json')))
  /** The package at `from`, whose add-on the program does not answer. */
  const unheld = (from) => {
    const asked = packages.manifestOf(from)
    const held = linkedVersions(linked, addonName(asked.name))
    const askers = askersOf(dir, from, all, packages)
    if (held.length === 0) wanted.add(asked.name)
    if (held.length === 0 && unused.has(asked.name)) return
    // `bare-media` loads bare-ffmpeg only for sound and video: whether its askers reach those.
    if (held.length === 0 && asked.name === 'bare-ffmpeg') video ||= askers.some((one) => one !== 'bare-media') || importersOf('bare-media', all, packages).some((file) => soundOrVideo(textOf(pathToFileURL(file))))
    const close = held.find((other) => answersFor(asked.name, asked.version, other))
    const late = LATE.get(asked.name)
    if (late !== undefined || (close === undefined && held.length > 0)) unfit.add(from)
    found.set(`${asked.name}@${asked.version}`, late !== undefined
      ? warning(where(from), late(asked.version, askers))
      : held.length === 0
      ? warning(where(from), words.addonAbsent(asked.name, asked.version, askers, packFor(asked.name, name)))
      : close === undefined
        ? warning(where(from), words.addonMajor(asked.name, asked.version, askers, held, ownVersions(asked.name, held)))
        : problem(where(from), words.addonVersion(asked.name, asked.version, askers, close)))
  }
  for (const one of all) {
    const deferred = one.target.startsWith('deferred:')
    const linkedIn = one.addon && one.target.startsWith('builtin:')
    if (one.addon && (!linkedIn || LATE.has(packages.manifestOf(packages.folderOf(one.importer)).name))) unheld(packages.folderOf(deferred || linkedIn ? one.importer : fileURLToPath(one.target)))
    // What a package's own table does not answer was said where it was resolved.
    else if (deferred && !one.specifier.startsWith('#')) {
      const importer = posix(relative(dir, one.importer))
      const own = !importer.split('/').includes('node_modules') && isBelow(dir, one.importer)
      const file = /^[./]/.test(one.specifier)
      const asked = file ? one.specifier : packageOf(one.specifier) ?? one.specifier
      const what = !own ? words.packageNeeds(packages.manifestOf(packages.folderOf(one.importer)).name, asked) : file ? words.importMissing(asked) : words.packageMissing(asked)
      found.set(`${importer} ${one.specifier}`, own ? problem(importer, what) : warning(importer, what))
    }
  }
  // A package that loads its add-on through a helper (`HELPERS`) is not traced, and would only fail in the tab. An old one may not even say that it has one.
  for (const { target } of all) {
    if (!target.startsWith('file:')) continue
    const from = packages.folderOf(fileURLToPath(target))
    if (from === dir) continue
    const asked = packages.manifestOf(from)
    const held = linkedVersions(linked, addonName(asked.name))
    if (packages.fieldsOf(from).addon !== true && held.length === 0) continue
    if (!held.some((other) => answersFor(asked.name, asked.version, other)) && ownOver(asked.name, asked.version, held) === undefined) unheld(from)
  }
  return { findings: [...found.values()], unfit: [...unfit], wanted: [...wanted], video }
}

/** A warning for each dependent of a package taken from the program's `packages/` whose range leaves the linked version out, where no test says that it will do. */
function rangesIn (dir, replaced, all, packages) {
  const found = []
  for (const [from, { name, installed, linked }] of replaced) {
    if (!sameMajor(installed, linked)) continue
    const dependents = new Set(all.filter((one) => one.target.startsWith('file:') && isBelow(from, fileURLToPath(one.target)) && !isBelow(from, one.importer)).map((one) => packages.folderOf(one.importer)))
    for (const dependent of dependents) {
      const range = rangeRefusing(dependent, name, linked)
      if (range !== undefined) found.push(warning(posix(relative(dir, join(dependent, 'package.json'))), words.addonRange(packages.manifestOf(dependent).name, name, range, linked)))
    }
  }
  return found
}

/** The systems a package's table of imports or exports names below `value`. */
const SYSTEMS = new Set(['android', 'darwin', 'freertos', 'ios', 'linux', 'win32'])
const systemsIn = (value) => [...new Set((Array.isArray(value) ? value : isFields(value) ? Object.values(value) : []).flatMap(systemsIn).concat(isFields(value) ? Object.keys(value).filter((key) => SYSTEMS.has(key)) : []))]

/** The errors of a name that a package's own table does not answer, and where the package is. */
const UNANSWERED = /^PACKAGE_(?:IMPORT_NOT_DEFINED|PATH_NOT_EXPORTED): Package (?:import specifier|subpath) '(.+?)' is not defined by "(imports|exports)" in '(file:.+)'$/

/**
 * Resolves as Bare does, but for a name that a package's table of imports or exports does not answer here: that is a module of `standIns` that refuses, or,
 * for a file that is only asked where it is, Bare's own refusal. `textOf` gives the text of a module that was read.
 */
function resolverOf (dir, packages, standIns, textOf) {
  const said = new Map()
  function * resolve (entry, parentURL, opts) {
    try {
      return yield * traverse.resolve.bare(entry, parentURL, opts)
    } catch (error) {
      const unanswered = UNANSWERED.exec(error.message)
      if (unanswered === null) throw error
      const [, asked, table, at] = unanswered
      const folder = dirname(fileURLToPath(at.endsWith('/') ? `${at}package.json` : at))
      const fields = packages.fieldsOf(folder)
      const { name } = packages.manifestOf(folder)
      const written = isFields(fields[table]) && asked in fields[table] ? fields[table][asked] : asked === '.' ? fields[table] : undefined
      const systems = systemsIn(written).sort()
      const importer = fileURLToPath(parentURL)
      // A name the project's own file made up is a mistake of its own.
      if (systems.length === 0 && isBelow(dir, importer) && !posix(relative(dir, importer)).split('/').includes('node_modules')) throw error
      said.set(`${folder} ${asked}`, warning(posix(relative(dir, join(folder, 'package.json'))), systems.length === 0 ? words.notDefined(name, asked) : words.platformMissing(name, asked, systems)))

      if (entry.type & (constants.ASSET | constants.ADDON)) return yield { resolution: new URL(`deferred:${entry.specifier}`) }
      const standIn = new URL(`${parentURL.href}.${asked.replace(/[^\w-]+/g, '-').replace(/^-/, '')}.cjs`)
      standIns.set(standIn.href, refusedText({
        what: `${name} ${words.shown(asked)}`,
        why: systems.length === 0 ? words.unnamed(name, asked) : words.keptFor(name, asked, systems),
        names: entry.names.filter((one) => one !== 'default' && /^[\w$]+$/.test(one)),
        atOnce: asksInTry(textOf(parentURL), entry.specifier)
      }))
      return yield { resolution: standIn }
    }
  }
  return { resolve, said }
}

/** Whether something between the entry and the package at `from` asks for what leads there where a failure is caught, and so has a way without it. */
function guarded (from, all, textOf) {
  const seen = new Set()
  const queue = all.filter((one) => one.target.startsWith('file:') && isBelow(from, fileURLToPath(one.target))).map((one) => one.target)
  for (const target of queue) {
    if (seen.has(target)) continue
    seen.add(target)
    for (const one of all) {
      if (one.target !== target || one.specifier === '#package') continue
      const importer = pathToFileURL(one.importer)
      if (asksInTry(textOf(importer), one.specifier)) return true
      queue.push(importer.href)
    }
  }
  return false
}

/** What packages find their add-on with. */
const HELPERS = new Set(['require-addon', 'node-gyp-build', 'node-gyp-build-optional-packages', 'bindings'])

/** Puts what refuses in place of the binding of each package of `unfit`, where nothing waits for it to fail as it is loaded: Bare refuses it there. */
function refuseUnfit (made, unfit, linked, all, packages, textOf) {
  for (const from of unfit) {
    if (guarded(from, all, textOf)) continue
    const { name, version } = packages.manifestOf(from)
    const why = LATE.has(name) ? words.NO_DAEMON : words.addonRefused(name, version, linkedVersions(linked, addonName(name)))
    const bindings = new Set(all.filter((one) => (one.addon || HELPERS.has(one.specifier)) && packages.folderOf(one.importer) === from).map((one) => one.importer))
    for (const file of bindings) made.write(pathToFileURL(file).href, refusedText({ what: name, why }), { type: 'script' })
  }
}

/** The bundle's resolutions with each place they lead to, `target`, as `change(target, importer)` has it. */
function rewritten (resolutions, change) {
  const inner = (value, importer) => (typeof value === 'string' ? change(value, importer) : Object.fromEntries(Object.entries(value).map(([key, one]) => [key, inner(one, importer)])))
  return Object.fromEntries(Object.entries(resolutions).map(([importer, imports]) => [importer, isFields(imports) ? inner(imports, importer) : imports]))
}

/** The packages of a bundle that load one of Bare's network packages and are none of Bare's own, whose use of them an app does not choose. */
function onNetwork (dir, all, packages) {
  const found = new Set()
  for (const { importer, target } of all) {
    if (!target.startsWith('file:') || !Object.hasOwn(NETWORK, packages.manifestOf(packages.folderOf(fileURLToPath(target))).name)) continue
    const from = packages.folderOf(importer)
    const { name } = packages.manifestOf(from)
    if (from !== dir && !name.startsWith('bare-')) found.add(name)
  }
  return [...found].sort()
}

/**
 * The bundle of one entry of the project at `dir`, with the findings of what it could not hold; no bytes where one of them
 * is a problem. `wanted` are the add-ons the program holds in no version, `video` whether sound or video is among what is asked (`media.js`); `replaced` lists the packages taken from the program's `packages/`, and `placed` the ones that came with them, `network` the packages that may open connections; `name` is the plugin's, `links` those of `linked.js`, and `unused` the add-ons the program lacks that the app is known not to load.
 * @returns {Promise<{ bytes?: Buffer, findings: object[], wanted?: string[], video?: boolean, replaced?: { name: string, installed: string, linked: string }[], placed?: { name: string, version: string }[], network?: string[] }>}
 */
export async function bundleOf (dir, entry, program, name = words.NAME, links = {}, unused = new Set()) {
  const sources = linkedSources(program, join(dir, 'node_modules'), links)
  const packages = packagesOf(sources)
  /** The bytes of each module read, by the address it was read at and the one it is named by, and the modules made here. */
  const read = new Map()
  const standIns = new Map()
  const textOf = (url) => read.get(url.href)?.toString('utf8') ?? ''
  const { resolve, said } = resolverOf(dir, packages, standIns, textOf)
  // An add-on whose own JavaScript runs over the linked binding is asked for by its own version, and answered by the linked one.
  const own = new Map(Object.keys(MAJORS).flatMap((addon) => { const held = linkedVersions(program.linked, addonName(addon)); return ownVersions(addon, held).map((version) => [`builtin:${addonName(addon)}@${version}`, `builtin:${addonName(addon)}@${ownOver(addon, version, held)}`]) }))
  const answer = (target) => own.get(target) ?? target
  try {
    const packed = () => pack(
      pathToFileURL(join(dir, entry)),
      { resolve, hosts: [HOST], builtins: [...program.linked, ...[...own.keys()].map((one) => one.slice('builtin:'.length))].map((addon) => ({ addon })), deferUnresolved: true },
      async (url) => {
        if (standIns.has(url.href)) return Buffer.from(standIns.get(url.href))
        const bytes = await sources.readModule(url)
        if (bytes !== null && /\.[cm]?[jt]sx?$/.test(url.pathname)) read.set(url.href, bytes)
        return bytes
      },
      sources.listPrefix,
      async (url) => {
        const real = await sources.resolveModule(url)
        if (read.has(url.href)) read.set(real.href, read.get(url.href))
        return real
      }
    )
    let made
    // What was read before a package of it was renewed is read again.
    for (let renewed = -1; renewed !== sources.renewed.count;) {
      renewed = sources.renewed.count
      made = await packed()
    }
    const all = resolutionsOf(made.resolutions)
    const missing = missingIn(dir, program.linked, all, packages, name, textOf, unused)
    const findings = [...missing.findings, ...said.values(), ...rangesIn(dir, sources.replaced, all, packages)]
    if (findings.some((one) => one.level === 'problem')) return { findings, wanted: missing.wanted, video: missing.video }
    refuseUnfit(made, missing.unfit, program.linked, all, packages, textOf)
    // Bare reads `deferred:#name` as no name at all: its error has the file a package keeps for other systems only from a place that is not there.
    made.resolutions = rewritten(made.resolutions, (target, importer) => (target.startsWith('deferred:#') ? pathToFileURL(join(packages.folderOf(fileURLToPath(importer)), `${target.slice('deferred:#'.length)}.not-for-wasix`)).href : answer(target)))
    made.addons = made.addons.map(answer)
    // The keys are made relative here: to the project, or to the folder above it that holds a hoisted package.
    const root = pack.root(Object.keys(made.files), pathToFileURL(`${dir}${sep}`))
    return { bytes: made.unmount(root).toBuffer(), findings, replaced: [...sources.replaced.values()], placed: [...sources.placed.keys()].map(packages.manifestOf), network: onNetwork(dir, all, packages), wanted: missing.wanted, video: missing.video }
  } catch (error) {
    return { findings: [problem(entry, words.traceFailed(error.message))] }
  }
}
