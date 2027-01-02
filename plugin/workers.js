// @ts-check
// Which files of a project are Bare workers. Three answers, in this order: the ones the option `entries` names; the ones a file
// of the page's side starts by a written path; and the ones that use Bare as a program does, that no other file of the project
// loads and that no build runs. The page's side is what the Electron main, preload and processes reach by loads. A path worked
// out as the app runs is never guessed at.
import { existsSync, lstatSync, readFileSync, readdirSync } from 'node:fs'
import { isAbsolute, join, posix } from 'node:path'
import { usesOfBare } from './bare.js'
import { maskCode } from './code.js'
import { hint, isFields, problem, warning } from './findings.js'
import { readProjectFile } from './project-file.js'
import * as words from './words.js'

const EXTENSIONS = ['', '.js', '.cjs', '.mjs', '.ts', '.cts', '.mts', '/index.js', '/index.cjs', '/index.mjs', '/index.ts']
const STARTERS = /^(pear-runtime|bare-sidecar|pear-run)($|\/)/
/** Folders whose files test or build the app and are no part of it. */
const OUTSIDE = /(^|\/)(tests?|__tests__|scripts|bench|benchmarks?|examples?)\//
const OUTSIDE_FILE = /(\.(test|spec|config)\.|(^|\/)(\.[^/]*rc|gulpfile|Gruntfile)\.[^/]*$|\.d\.[cm]?ts$)/
/** A written path handed to something that starts or loads a file of its own. */
const LOADERS = /(?:require\.resolve|import\.meta\.resolve|new\s+(?:Bare\.)?(?:Thread|Worker)(?:\.create)?|new\s+URL)\s*\(\s*"(\d+)"/g
const STARTED = /(?:require\.resolve|\.run|new\s+Sidecar)\s*\(\s*"(\d+)"\s*[,)]/g
/** A path written out, from the file it stands in. */
const RESOLVED = String.raw`(?:require|import\.meta)\.resolve\s*\(\s*"(\d+)"\s*\)`
const URL_HERE = String.raw`new\s+URL\s*\(\s*"(\d+)"\s*,\s*import\.meta\.url\s*\)`
const PATHS = new RegExp(`${RESOLVED}|${URL_HERE}`, 'g')
/** What a start is handed when its path is written out. */
const WRITTEN = String.raw`(?:"|\)|\s|${RESOLVED}|(?:fileURLToPath\s*\(\s*)?${URL_HERE})`
/** The names a file gives what it loads from a package that starts workers. */
const BOUND = /(?:(?:const|let|var)\s+([\w$]+)\s*=\s*require\s*\(|\bimport\s+([\w$]+)\s+from)\s*"(\d+)"/g

/** A written path, also one joined to the folder of the file it stands in, and what it is handed to. */
const PATH = String.raw`(?:(?:[\w$]+\s*\.\s*)?pathToFileURL\s*\(\s*)?(?:${RESOLVED}|${URL_HERE}|(?:[\w$]+\s*\.\s*)?(?:join|resolve)\s*\(\s*__dirname((?:\s*,\s*"\d+")+)\s*\)|"(\d+)")`
const BARE_COMMAND = new RegExp(String.raw`\b(spawn|spawnSync|exec|execSync|execFile|execFileSync|fork)\s*\(\s*"(\d+)"\s*,\s*\[\s*${PATH}`, 'g')
const THREAD = new RegExp(String.raw`\bnew\s+(?:[\w$]+\s*\.\s*)?[\w$]*Worker\s*\(\s*${PATH}`, 'g')
const UTILITY = new RegExp(String.raw`\butilityProcess\s*\.\s*fork\s*\(\s*${PATH}`, 'g')

/** An entry as the bundles are named by it: from the project's folder, `/` for every separator, no leading `./`. */
export const entryOf = (written) => posix.normalize(written)

export const isFile = (path) => {
  try {
    return lstatSync(path).isFile()
  } catch {
    return false
  }
}

/** The project file that `written`, a path read from the folder `from`, leads to. */
function fileAt (dir, from, written) {
  if (written.includes('\\') || isAbsolute(written)) return undefined
  const base = posix.join(from, written)
  if (base === '..' || base.startsWith('../') || base.split('/').includes('node_modules')) return undefined
  const found = EXTENSIONS.map((extension) => `${base}${extension}`).find((path) => isFile(join(dir, path)))
  return found
}

/** The option `entries`, checked; `undefined` where it is not written. */
export function checkedEntries (dir, options, name = words.NAME) {
  const findings = Object.keys(options).filter((key) => key !== 'entries').map((key) => problem(words.PROJECT_FILE, words.unknownOption(key, name)))
  if (!Object.hasOwn(options, 'entries')) return { entries: undefined, findings }
  const written = options.entries
  if (!Array.isArray(written) || written.length === 0 || !written.every((one) => typeof one === 'string' && one !== '' && !isAbsolute(one))) {
    return { entries: [], findings: [...findings, problem(words.PROJECT_FILE, words.entriesShape(written, name))] }
  }
  const entries = new Set()
  for (const shown of written) {
    const entry = entryOf(shown)
    if (entry === '..' || entry.startsWith('../')) findings.push(problem(words.PROJECT_FILE, words.entryOutside(shown, name)))
    else if (entries.has(entry)) findings.push(problem(words.PROJECT_FILE, words.entryRepeated(shown, name)))
    else if (!isFile(join(dir, entry))) findings.push(problem(words.PROJECT_FILE, words.entryMissing(shown, name)))
    else entries.add(entry)
  }
  return { entries: [...entries], findings }
}

/** Whether `path` is in a folder below the root that installs dependencies of its own and is no workspace: a program of its own. */
function inOtherProgram (dir, path, cache) {
  const root = cache.get('') ?? readPackage(dir)
  cache.set('', root)
  const workspaces = Array.isArray(root.workspaces) ? root.workspaces : (root.workspaces?.packages ?? [])
  for (let folder = posix.dirname(path); folder !== '.'; folder = posix.dirname(folder)) {
    let held = cache.get(folder)
    if (held === undefined) cache.set(folder, held = readPackage(join(dir, folder)))
    const listed = workspaces.some((one) => folder === one.replace(/^\.\/|\/\*?\*?$/g, '') || (one.endsWith('*') && folder.startsWith(one.replace(/^\.\/|\*+$/g, ''))))
    if (isFields(held.dependencies) && Object.keys(held.dependencies).length > 0 && !listed) return true
  }
  return false
}

function readPackage (dir) {
  const file = join(dir, 'package.json')
  try {
    const parsed = existsSync(file) ? JSON.parse(readFileSync(file, 'utf8')) : {}
    return isFields(parsed) ? parsed : {}
  } catch {
    return {}
  }
}

/** The starts of a file of the project by something else than a package of `STARTERS`: `bare`, the ones `spawn` makes with the `bare` command, and `others`, with what each is handed to. */
function otherStarts (dir, from, code, strings, specifiers) {
  /** The file the last four groups of a match of `PATH` lead to. */
  const fileOf = (groups) => {
    const [resolved, url, joined, plain] = groups
    if (joined !== undefined) return fileAt(dir, from, posix.join(...[...joined.matchAll(/"(\d+)"/g)].map((one) => strings[Number(one[1])])))
    const written = strings[Number(resolved ?? url ?? plain)]
    return fileAt(dir, from, written) ?? (plain === undefined ? undefined : fileAt(dir, '.', written))
  }
  const loads = (name) => specifiers.some((specifier) => specifier.replace(/^node:/, '') === name)
  const found = { bare: [], others: [] }
  const other = (match, groups, how) => { const file = fileOf(groups); if (file !== undefined) found.others.push({ file, how, line: code.slice(0, match.index).split('\n').length }) }
  if (loads('child_process')) {
    for (const match of code.matchAll(BARE_COMMAND)) {
      if (strings[Number(match[2])] !== 'bare') continue
      if (match[1] !== 'spawn') other(match, match.slice(3), `child_process.${match[1]}()`)
      else found.bare.push(...[fileOf(match.slice(3))].filter(Boolean))
    }
  }
  const threads = ['worker_threads', 'bare-worker'].find(loads)
  if (threads !== undefined) for (const match of code.matchAll(THREAD)) other(match, match.slice(1), threads === 'bare-worker' ? threads : `a thread of ${threads}`)
  if (loads('electron')) for (const match of code.matchAll(UTILITY)) other(match, match.slice(1), 'utilityProcess.fork()')
  return found
}

/** What is read of one source: where it starts, loads, names a path and computes a start. */
function readSource (dir, source) {
  const { code, strings } = maskCode(source.text)
  const from = posix.dirname(source.path)
  const lineAt = (index) => code.slice(0, index).split('\n').length
  const specifiers = source.loads.map((load) => load.specifier)
  const starts = specifiers.some((specifier) => STARTERS.test(specifier))
  const uses = usesOfBare(code, specifiers)
  // `.run` and `new Sidecar` read a path from the app's root, `require.resolve` from the file.
  const started = [...code.matchAll(STARTED)].map((match) => {
    const written = strings[Number(match[1])]
    const resolved = match[0].startsWith('require') ? fileAt(dir, from, written) : written.startsWith('.') || !written.startsWith('/') ? fileAt(dir, '.', written) ?? fileAt(dir, from, written) : undefined
    return { match: match[0], file: match[0].startsWith('require') && !written.startsWith('.') ? undefined : resolved }
  }).flatMap((one) => (one.file === undefined ? [] : [one.file]))
  // A bare specifier to `resolve` is a package; to `new URL` it is a file beside.
  const paths = [...code.matchAll(PATHS)].flatMap((match) => {
    const written = strings[Number(match[1] ?? match[2])]
    return match[1] !== undefined && !written.startsWith('.') ? [] : fileAt(dir, from, written) ?? []
  })
  const loaded = [...code.matchAll(LOADERS)].flatMap((match) => fileAt(dir, from, strings[Number(match[1])]) ?? [])
  // A thread of a worker is named beside the file that starts it, often built from import.meta.url: its own file name is enough.
  const threads = uses.bare && !uses.packer ? strings.filter((written) => /\.[cm]?[jt]s$/.test(written) && !written.startsWith('/')).flatMap((written) => fileAt(dir, from, written) ?? []) : []
  const { bare: run, others } = otherStarts(dir, from, code, strings, specifiers)
  return {
    path: source.path,
    ...uses,
    starts,
    started: [...(starts ? started : []), ...run],
    runsBare: run.length > 0,
    updaters: starts ? madeOf(code, strings).map(lineAt) : [],
    others,
    paths,
    loads: source.loads.flatMap((load) => load.file ?? []),
    named: [...loaded, ...threads],
    computed: starts ? computedStarts(code, strings).map((match) => `${source.path} line ${String(lineAt(match.index))}`) : [],
    electron: specifiers.includes('electron')
  }
}

/** The files `package.json` scripts run with `node` or `bare`. */
function runByScripts (dir) {
  const { scripts } = readPackage(dir)
  const found = new Set()
  for (const script of isFields(scripts) ? Object.values(scripts) : []) {
    for (const command of typeof script === 'string' ? script.split(/&&|\|\||[;|&]/) : []) {
      const words = command.trim().split(/\s+/).map((word) => word.replace(/^["']|["']$/g, ''))
      const runner = words.findIndex((word) => /(^|\/)(node|bare)$/.test(word))
      if (runner === -1) continue
      for (let at = runner + 1; at < words.length; at += 1) {
        if (/^(-r|--require|--import|--loader|--experimental-loader|--env-file)$/.test(words[at])) at += 1
        else if (!words[at].startsWith('-')) {
          const file = fileAt(dir, '.', words[at])
          if (file !== undefined) found.add(file)
          break
        }
      }
    }
  }
  return found
}

/** Where a file starts a worker by a path worked out as it runs: `run` of what it loaded to start one, or `new Sidecar`. */
function computedStarts (code, strings) {
  const boundTo = (from) => [...code.matchAll(BOUND)].filter((match) => from.test(strings[Number(match[3])])).map((match) => (match[1] ?? match[2]).replace(/\$/g, '\\$&'))
  const receiver = [String.raw`[\w$]*(?:[Pp]ear|[Rr]untime)[\w$]*`, ...boundTo(STARTERS)].join('|')
  const constructor = ['Sidecar', ...boundTo(/^bare-sidecar($|\/)/)].join('|')
  const runs = boundTo(/^pear-run($|\/)/).map((name) => String.raw`|\b${name}`).join('')
  return [...code.matchAll(new RegExp(String.raw`(?:\b(?:${receiver})\s*\??\.run|new\s+(?:${constructor})${runs})\s*\(\s*(?!${WRITTEN})`, 'g'))]
}

/** Where a file makes an instance of what it loaded from `pear-runtime`. */
function madeOf (code, strings) {
  const names = [...code.matchAll(BOUND)].filter((match) => /^pear-runtime($|\/)/.test(strings[Number(match[3])])).map((match) => (match[1] ?? match[2]).replace(/\$/g, '\\$&'))
  return names.length === 0 ? [] : [...code.matchAll(new RegExp(String.raw`\bnew\s+(?:${names.join('|')})\s*\(`, 'g'))].map((match) => match.index)
}

/** The files reached from `from` by loads, in the order they are reached. */
function reachedFrom (byPath, from) {
  const order = []
  const queue = [...from]
  for (let at = 0; at < queue.length; at += 1) {
    const one = byPath.get(queue[at])
    if (one === undefined || order.includes(one)) continue
    order.push(one)
    queue.push(...one.loads)
  }
  return order
}

/** A project that is one program has one worker, the file `server.run` or `terminal.run` names, and whatever `entries` adds: nothing is guessed. */
function programWorkers (app, key, entries, findings) {
  const written = app[key].run
  const run = entryOf(written)
  const found = run !== '..' && !run.startsWith('../') && !isAbsolute(run) && isFile(join(app.dir, run))
  if (!found) findings.push(problem(words.PROJECT_FILE, words.programMissing(key, written)))
  if (findings.length > 0) return { named: [], guessed: [], findings }
  const others = entries.filter((one) => one !== run)
  return { named: [run, ...others], guessed: [], findings: [hint(words.PROJECT_FILE, words.programFound(key, run, others))] }
}

const outside = (path) => OUTSIDE.test(path) || OUTSIDE_FILE.test(path)

const MODULE = /<script\b([^>]*)>([\s\S]*?)<\/script/gi
/** What the text of a module script loads by a written name. */
const IMPORTED = /\b(?:import|from)\s*\(?\s*["']([^"'\n]+)["']/g
/** Folders of a project that hold none of its own pages, and the ones a site's first page stands in. */
const NO_PAGES = /^(\..*|node_modules|dist|build|out|coverage|target|vendor)$/
const FIRST_PAGE = /^((src|public|app|www)\/)?index\.html?$/i

/** The HTML files of the project, from its folder. */
function htmlFiles (dir, from = '.') {
  return readdirSync(join(dir, from), { withFileTypes: true }).flatMap((entry) => {
    const path = posix.join(from, entry.name)
    if (entry.isDirectory()) return NO_PAGES.test(entry.name) ? [] : htmlFiles(dir, path)
    return entry.isFile() && /\.html?$/i.test(entry.name) ? [path] : []
  })
}

/** The scripts of the page at `page`: `files`, the ones it names, and what the ones written in it load, as a source of the project has it. */
function scriptsOf (dir, page) {
  const from = posix.dirname(page)
  // An address written from the root is from the site's, which the page's own folder or the project's stands for.
  const named = (written) => fileAt(dir, from, written.replace(/^\//, '')) ?? fileAt(dir, '.', written.replace(/^\//, ''))
  const files = []
  const loads = []
  for (const [, attributes, text] of readFileSync(join(dir, page), 'utf8').matchAll(MODULE)) {
    const src = /\bsrc\s*=\s*["']([^"']+)["']/i.exec(attributes)?.[1]
    if (src !== undefined) files.push(...[named(src)].filter(Boolean))
    else if (/\btype\s*=\s*["']?module\b/i.test(attributes)) for (const [, specifier] of text.matchAll(IMPORTED)) loads.push({ specifier, line: 1, ...(/^[./]/.test(specifier) ? { file: named(specifier) } : {}) })
  }
  return { files, written: loads.length === 0 ? [] : [{ path: page, text: '', loads }] }
}

/**
 * The page's own code, `workers` apart, as `reached` takes it: the files it starts from, and the project's sources with the scripts that stand in a page
 * itself. An Electron app's is its main, preload, processes and page. Another site's is what its HTML pages load, and where none loads a file of the
 * project, as in a framework that writes its pages, every file but the ones that only Node runs.
 */
export function pageSide (app, workers) {
  const sources = app.sources()
  const byPath = new Map(sources.map((source) => [source.path, source]))
  const electron = app.electron
  const pages = electron === undefined
    ? htmlFiles(app.dir).filter((path) => !outside(path))
    : [readProjectFile(app.dir).electron?.page].filter((page) => typeof page === 'string' && fileAt(app.dir, '.', page) !== undefined).map(entryOf)
  const scripts = pages.map((page) => scriptsOf(app.dir, page))
  const written = scripts.flatMap((one) => one.written)
  const fromPages = scripts.flatMap((one) => one.files)
  const parts = electron === undefined ? [] : [electron.main, electron.preload, ...electron.processes].filter(Boolean).map(entryOf)
  const known = (path) => byPath.has(path) && !workers.includes(path)

  const files = [...parts, ...fromPages.filter(known), ...written.map((one) => one.path)]
  // A page of its documentation says nothing of what a framework's own pages load.
  const byPages = fromPages.some(known) || written.some((one) => FIRST_PAGE.test(one.path) || one.loads.some((load) => load.file !== undefined && known(load.file)))
  if (electron === undefined && !byPages) {
    const scripted = runByScripts(app.dir)
    const nodeOnly = new Set(reachedFrom(new Map(sources.map((source) => [source.path, { path: source.path, loads: source.loads.flatMap((load) => load.file ?? []) }])), scripted).map((one) => one.path))
    files.push(...sources.filter((source) => !outside(source.path) && known(source.path) && !nodeOnly.has(source.path) && !readSource(app.dir, source).bare).map((source) => source.path))
  }

  // A web Worker of the page is its code too, though no import leads there.
  const all = new Set(files)
  for (const path of all) {
    const source = byPath.get(path)
    if (source === undefined) continue
    for (const file of [...source.loads.flatMap((load) => load.file ?? []), ...readSource(app.dir, source).named]) if (known(file)) all.add(file)
  }
  for (const one of written) for (const load of one.loads) if (load.file !== undefined && known(load.file)) all.add(load.file)
  return { files: [...all], sources: [...sources, ...written] }
}

/**
 * The workers of the project `app` (a `PluginApp`): `named` first, in the order they are written, then `guessed`, sorted. `none` is the finding that
 * says there is none, for a caller that has an answer for it, and `runsBare` whether the page's side runs one with the `bare` command.
 * @returns {{ named: string[], guessed: string[], findings: object[], none?: object, runsBare?: boolean }}
 */
export function findWorkers (app, name = words.NAME) {
  const { entries, findings } = checkedEntries(app.dir, app.options, name)
  for (const key of ['server', 'terminal']) if (app[key] !== undefined) return programWorkers(app, key, entries ?? [], findings)
  if (entries !== undefined) {
    if (findings.length > 0) return { named: [], guessed: [], findings }
    // What the page's side hands each to is not read: the developer named them.
    return { named: entries, guessed: [], findings: [hint(words.PROJECT_FILE, words.workersFound(entries, [], true))], runsBare: app.sources().some((source) => readSource(app.dir, source).runsBare) }
  }

  const electron = app.electron
  const parts = new Set(electron === undefined ? [] : [electron.main, electron.preload, ...electron.processes].filter(Boolean).map(entryOf))
  const read = app.sources().filter((source) => !outside(source.path)).map((source) => readSource(app.dir, source))
  const byPath = new Map(read.map((one) => [one.path, one]))
  const main = electron === undefined ? [] : reachedFrom(byPath, [entryOf(electron.main)])
  const ordered = [...main, ...read.filter((one) => !main.includes(one))]
  const page = new Set(reachedFrom(byPath, parts))
  // With no Electron parts, what is not written for Bare is the page's.
  const isPage = (one) => page.has(one) || (electron === undefined && !one.bare)

  // `require.resolve` beside a start of a worker may name the file of a thread or a process of Node's.
  const isOther = (one, file) => one.others.some((other) => other.file === file) && byPath.get(file)?.bare !== true
  const startsOf = (one) => [
    ...(isPage(one) || !one.bare ? one.started.filter((file) => !isOther(one, file)) : []),
    ...(isPage(one) ? one.paths.filter((path) => byPath.get(path)?.bare === true) : [])
  ]
  const named = [...new Set(ordered.flatMap(startsOf))].filter((path) => !parts.has(path))
  const scripted = runByScripts(app.dir)
  const isTool = (one) => one.packer || scripted.has(one.path)
  // A build's own paths say nothing of what the app loads.
  const loaded = new Set(ordered.flatMap((one) => [...one.loads, ...(isTool(one) ? [] : one.named)].filter((file) => file !== one.path)))
  const cache = new Map()
  const guessed = ordered
    .filter((one) => one.program && !isTool(one) && !one.electron && !parts.has(one.path) && !loaded.has(one.path) && !named.includes(one.path) && !inOtherProgram(app.dir, one.path, cache))
    .map((one) => one.path)
    .sort((a, b) => (a < b ? -1 : a > b ? 1 : 0))

  const computed = ordered.flatMap((one) => one.computed)
  for (const one of ordered.filter(isPage)) for (const line of one.updaters) findings.push(hint(one.path, words.updaterInPage(line)))
  if (named.length + guessed.length === 0) {
    const none = warning(words.PROJECT_FILE, words.noWorker(computed, name))
    // A start by a path nobody could follow is still a worker.
    return { named, guessed, findings: [...findings, none], ...(computed.length === 0 ? { none } : {}) }
  }
  findings.push(hint(words.PROJECT_FILE, words.workersFound(named, guessed, false, computed, name)))
  for (const one of ordered.filter(isPage)) for (const { file, how, line } of one.others) if (named.includes(file) || guessed.includes(file)) findings.push(warning(one.path, words.startsNothing(file, line, how)))
  return { named, guessed, findings, runsBare: ordered.some((one) => one.runsBare && !isTool(one)) }
}
