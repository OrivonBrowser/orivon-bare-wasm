// @ts-check
// Every sentence the plugin says to a developer.

/** The name of the package, which the sentences and the options of orivon.json go by. */
export const NAME = 'orivon-bare-wasm'
export const PROJECT_FILE = 'orivon.json'
export const PROGRAM_ENV = 'ORIVON_BARE_PROGRAM'
const entriesSample = (name) => `"plugins": { "${name}": { "entries": ["path/to/worker.js"] } }`

/** A value as a message shows it: a string quoted and cut at 100 characters, anything else by its kind. */
export function shown (value) {
  if (typeof value === 'string') return JSON.stringify(value.length > 100 ? `${value.slice(0, 100)}...(${String(value.length)} chars)` : value)
  if (value === undefined) return 'undefined'
  if (value === null || typeof value === 'boolean' || Number.isFinite(value)) return JSON.stringify(value)
  if (typeof value === 'number') return String(value)
  if (Array.isArray(value)) return `an array of length ${String(value.length)}`
  return typeof value === 'object' ? 'an object' : `a ${typeof value}`
}

export const counted = (count, noun) => `${String(count)} ${noun}${count === 1 ? '' : 's'}`

export const sizeOf = (bytes) => {
  if (bytes < 1024) return counted(bytes, 'byte')
  return bytes < 1024 * 1024 ? `${(bytes / 1024).toFixed(1)} KiB` : `${(bytes / 1024 / 1024).toFixed(1)} MiB`
}

export const unknownOption = (key, name = NAME) => `${name} knows one option, "entries", and not ${shown(key)}`
export const entriesShape = (got, name = NAME) =>
  `${name}: "entries" must be a non-empty array of worker files, each a path from the folder that holds orivon.json and none of them absolute, got ${shown(got)}`
export const entryOutside = (entry, name = NAME) =>
  `${name}: "entries" lists ${shown(entry)}, which leads outside the folder that holds orivon.json: the worker is bundled from that folder, so list a path inside it`
export const entryMissing = (entry, name = NAME) => `${name}: "entries" lists ${shown(entry)}, and there is no such file: paths start at the folder that holds orivon.json`
export const entryRepeated = (entry, name = NAME) => `${name}: "entries" lists ${shown(entry)} more than once`

/** The one line that says which files are workers. `named` are written by the app or in the options, `guessed` use Bare and are loaded by no file, `computed` are the places a start is by a path worked out as the app runs. */
export function workersFound (named, guessed, fromOptions, computed = [], name = NAME) {
  const said = named.length === 0 ? [] : [`${named.join(', ')} (${fromOptions ? 'as "entries" names them' : 'started by a written path'})`]
  if (guessed.length > 0) said.push(`${guessed.join(', ')} (${guessed.length === 1 ? 'it uses' : 'they use'} Bare and the app loads ${guessed.length === 1 ? 'it' : 'them'} from nowhere else)`)
  const other = guessed.length > 0 ? `; to choose them yourself, write ${entriesSample(name)}` : ''
  const also = computed.length === 0 ? '' : `. A worker is also started by a path worked out as the app runs, at ${computed.join(', ')}: if it is none of these, name it in "entries"`
  return `workers: ${said.join(', ')}${other}${also}`
}

export const noWorker = (starts, name = NAME) => {
  const where = starts.length === 0 ? '' : ` A worker is started by a path worked out as the app runs, at ${starts.join(', ')}.`
  return `${name} found no worker, so none is bundled and a start of one fails.${where} Name the worker's file in orivon.json: ${entriesSample(name)}, a path from the folder that holds orivon.json; a file below node_modules will do`
}

/** A file that was taken for a worker and could not be bundled. */
export const guessLeftOut = (reason, name = NAME) =>
  `is left out of the workers, as it could not be bundled: ${reason}. If the app never starts it, write "entries" to name the others (${entriesSample(name)}); if it does, mend this and name it there`

export const traceFailed = (reason) => `cannot be followed, so the worker cannot be bundled: ${reason}`
export const packageMissing = (name) =>
  `imports ${shown(name)}, which is in no node_modules folder from here upward, so the worker cannot be bundled: install it, or take the import out`
export const importMissing = (path) => `imports ${shown(path)}, and there is no such file, so the worker cannot be bundled`
export const packageNeeds = (name, needs) =>
  `${shown(name)} depends on ${shown(needs)}, which is in no node_modules folder from it upward, so the bundle leaves it out: a worker that loads it stops there`

export const programUnreadable = (reason) => `cannot be read, so the worker has no program: ${reason}`
export const linkedShape = 'must hold {"sha256": "<hex>", "linked": ["name@version", ...]}: the program\'s hash and the add-ons linked into it, and optionally "bare": "<version>"'
export const programHash = (got, want) => `has the sha256 ${got} and linked.json beside it says ${String(want)}: it is not the program that was listed, so it is not copied`
export const programNotWasm = 'is not a WebAssembly module'
export const noNotices = 'is not there, so the site ships the program without the licences of what is linked into it: keep THIRD-PARTY-NOTICES beside the program'

const asker = (name, askers) => shown(askers.length === 0 ? name : askers.join(', '))

/** An add-on a bundle needs that the program holds in another major version: who asks for it, and the versions that are linked. */
export const addonMissing = (name, version, askers, held) =>
  `${asker(name, askers)} asks for the add-on ${name}@${version}, which bare.wasm does not hold (it holds ${held.join(', ')}, another major version: install a version of that major): a WebAssembly worker loads only the add-ons linked into it`
/** An add-on the program holds in no version. Its package may load it on one system alone, as an installer for Windows does. */
export const addonAbsent = (name, version, askers, pack) =>
  `${asker(name, askers)} asks for the add-on ${name}@${version}, which bare.wasm does not hold: the worker runs, and the code that loads this add-on fails there, as it does under Bare on a system the add-on was not built for${pack === undefined ? '' : `. ${pack} holds it: install it with "npm install --save-dev ${pack}"`}`
export const addonVersion = (name, version, askers, linked) =>
  `${asker(name, askers)} asks for the add-on ${name}@${version}, and bare.wasm holds ${linked}, whose binding fits only its own JavaScript: install ${name}@${linked}, or use a release of the program that has packages/ beside bare.wasm`
/** One line for every package whose JavaScript was taken from the program's `packages/`. */
export const addonsReplaced = (all, name = NAME) =>
  `${name}: bare.wasm holds another version of ${counted(all.length, 'package')}, so the worker gets the JavaScript of the linked one, from the program's packages/: ${all.map((one) => `${one.name} ${one.installed} -> ${one.linked}`).join(', ')}`
export const addonRange = (dependent, name, range, linked) =>
  `${shown(dependent)} asks for ${name} ${shown(range)}, and the worker gets ${linked}, which is outside it: check that the worker works, or ask for a version that takes ${linked}`

export const bundled = (entries, bytes, name = NAME, what = 'worker') => `${name}: a WebAssembly ${what}, bare.wasm and ${counted(entries, 'bundle')}, ${sizeOf(bytes)}`

export const serverFound = (run, others) => `server: ${run} is run by Bare${others.length === 0 ? '' : `, and "entries" adds ${others.join(', ')}`}`
export const serverMissing = (run) => `"server.run" names ${shown(run)}, and there is no such file below the folder that holds orivon.json`
/** The files of `server.files` too large to hold the start for. */
export const filesLater = (count, bytes, name = NAME) =>
  `${name}: ${counted(count, 'file')} of "server.files" (${sizeOf(bytes)}) are written into the site's files after the server has started, so that they do not hold it: on a first visit, a read in the first moments may not find them`
export const stepsAside = (pack, written) =>
  `${NAME}: ${pack} holds a program with these add-ons, so it takes this plugin's place${written ? `; the options of "${NAME}" are not read, write them under "${pack}"` : ''}`
