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

const TCP = { connect: '"connect": ["example.com:443"]', listen: '"listen": { "local": ["8080"] }' }
const capability = (kind) => `"capabilities": { "net": { "tcp": { ${TCP[kind]} } } }`
/** A connection (`connect`) or a server (`listen`) of a worker whose address only the running code knows. */
export const addressUnread = (line, kind) => kind === 'connect'
  ? `line ${String(line)} connects to an address that is not written in the code, and Orivon refuses a connection the site does not ask for: name what it reaches in orivon.json, as ${capability(kind)}`
  : `line ${String(line)} opens a port that is not written in the code, and Orivon refuses one the site does not ask for: name it in orivon.json, as ${capability(kind)}, or under "network" for other devices to reach it`
/** A UDP socket of a worker's own file. */
export const udpUnread = (line) =>
  `line ${String(line)} opens a UDP socket, and Orivon refuses a port or a peer the site does not ask for: name them in orivon.json, as "capabilities": { "net": { "udp": { "bind": { "local": ["5000"] }, "send": ["example.com:53"] } } }`
/** The same of packages, whose calls are not read. */
export const packagesReach = (names) =>
  `${names.map(shown).join(', ')} may connect to servers or open ports over TCP, which only the running code knows. Orivon refuses what the site does not ask for: where the worker uses ${names.length === 1 ? 'it' : 'them'} so, name the servers and ports in orivon.json, as ${capability('connect')} and ${capability('listen')}`

/** The one line that says which files are workers. `named` are written by the app or in the options, `guessed` use Bare and are loaded by no file, `computed` are the places a start is by a path worked out as the app runs. */
export function workersFound (named, guessed, fromOptions, computed = [], name = NAME) {
  const said = named.length === 0 ? [] : [`${named.join(', ')} (${fromOptions ? 'as "entries" names them' : 'named by a written path'})`]
  if (guessed.length > 0) said.push(`${guessed.join(', ')} (${guessed.length === 1 ? 'it uses' : 'they use'} Bare and the app loads ${guessed.length === 1 ? 'it' : 'them'} from nowhere else)`)
  const other = guessed.length > 0 ? `; to choose them yourself, write ${entriesSample(name)}` : ''
  const also = computed.length === 0 ? '' : `. A worker is also started by a path worked out as the app runs, at ${computed.join(', ')}: if it is none of these, name it in "entries"`
  return `workers: ${said.join(', ')}${other}${also}`
}

export const noWorker = (starts, name = NAME) => {
  const where = starts.length === 0 ? '' : ` A worker is started by a path worked out as the app runs, at ${starts.join(', ')}.`
  return `${name} found no worker, so none is bundled and a start of one fails.${where} Name the worker's file in orivon.json: ${entriesSample(name)}, a path from the folder that holds orivon.json; a file below node_modules will do`
}

/** A worker that a file of the page hands, at `line`, to `how`, which runs Node's JavaScript or runs in Bare alone. */
export const startsNothing = (worker, line, how) =>
  `hands ${worker} to ${how} at line ${String(line)}, and nothing starts it there: it is a Bare worker. Start it with PearRuntime.run(entrypoint, args) of pear-runtime or new Sidecar(entrypoint, args) of bare-sidecar`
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

/** What a package says of an import or an export it keeps for other systems: `systems` are the ones it names. */
export const keptFor = (name, specifier, systems) => `${shown(name)} has ${shown(specifier)} for ${systems.join(', ')} and not for wasix, the platform of a worker in a page`
export const platformMissing = (name, specifier, systems) =>
  `${keptFor(name, specifier, systems)}: the worker runs, and the code that uses it throws there`
export const unnamed = (name, specifier) => `${shown(name)} names nothing for ${shown(specifier)} in its package.json`
export const notDefined = (name, specifier) => `${unnamed(name, specifier)}: the worker runs, and the code that uses it throws there`

const asker = (name, askers) => shown(askers.length === 0 ? name : askers.join(', '))

const other = (name, held, own) => [...held, ...own].map((version) => `${name}@${version}`).join(' or ')
/** An add-on a worker needs that the program holds in another major version: who asks for it, the versions that are linked and the older ones that run over them. */
export const addonMajor = (name, version, askers, held, own = []) =>
  `${asker(name, askers)} asks for the add-on ${name}@${version}, and bare.wasm holds another major version, ${held.join(', ')}: the worker runs, and the code that uses this add-on throws there. Install ${other(name, held, own)} where it is used`
export const addonRefused = (name, version, held) => `bare.wasm holds ${held.map((one) => `${name}@${one}`).join(', ')} and the app has ${name}@${version}, whose JavaScript does not fit it`
/** An add-on the program holds in no version. Its package may load it on one system alone, as an installer for Windows does. */
export const addonAbsent = (name, version, askers, pack) =>
  `${asker(name, askers)} asks for the add-on ${name}@${version}, which bare.wasm does not hold: the worker runs, and the code that loads this add-on fails there, as it does under Bare on a system the add-on was not built for${pack === undefined ? '' : `. ${pack} holds it: install it with "npm install --save-dev ${pack}"`}`
/** Why `bare-daemon` starts none. */
export const NO_DAEMON = 'a program in a tab starts no daemon, which would go on after it has ended'
export const daemonAbsent = (version, askers) => `${asker('bare-daemon', askers)} asks for bare-daemon@${version}: ${NO_DAEMON}, so the program runs and the start of its daemon fails`
export const addonVersion = (name, version, askers, linked) =>
  `${asker(name, askers)} asks for the add-on ${name}@${version}, and bare.wasm holds ${linked}, whose binding fits only its own JavaScript: install ${name}@${linked}, or use a release of the program that has packages/ beside bare.wasm`
/** One line for every package whose JavaScript was taken from the program's `packages/`, and `placed`, what came with them that the app does not have. */
export const addonsReplaced = (all, name = NAME, placed = []) =>
  `${name}: bare.wasm holds another version of ${counted(all.length, 'package')}, so the worker gets the JavaScript of the linked one, from the program's packages/: ${all.map((one) => `${one.name} ${one.installed} -> ${one.linked}`).join(', ')}${placed.length === 0 ? '' : `; with what they need and the app does not have: ${placed.join(', ')}`}`
export const addonRange = (dependent, name, range, linked) =>
  `${shown(dependent)} asks for ${name} ${shown(range)}, and the worker gets ${linked}, which is outside it: check that the worker works, or ask for a version that takes ${linked}`

export const bundled = (entries, bytes, name = NAME, what = 'worker', program = 'bare.wasm') => `${name}: a WebAssembly ${what}, ${program} and ${counted(entries, 'bundle')}, ${sizeOf(bytes)}`

/** `key` is the block of orivon.json that names the program: `server` or `terminal`. */
export const programFound = (key, run, others) => `${key}: ${run} is run by Bare${others.length === 0 ? '' : `, and "entries" adds ${others.join(', ')}`}`
export const programMissing = (key, run) => `"${key}.run" names ${shown(run)}, and there is no such file below the folder that holds orivon.json`
/** The files of `server.files` or `terminal.files` too large to hold the start for. */
export const filesLater = (count, bytes, name = NAME, key = 'server') =>
  `${name}: ${counted(count, 'file')} of "${key}.files" (${sizeOf(bytes)}) are written into the site's files after the ${key === 'server' ? 'server' : 'program'} has started, so that they do not hold it: on a first visit, a read in the first moments may not find them`
export const stepsAside = (pack, written) =>
  `${NAME}: ${pack} holds a program with these add-ons, so it takes this plugin's place${written ? `; the options of "${NAME}" are not read, write them under "${pack}"` : ''}`

/** The add-ons the page runs on its own thread, each with its size and the other versions the app has installed. */
export const pageAddons = (all, name = NAME) => {
  const other = all.filter((one) => one.other.length > 0).map((one) => `${one.name} ${one.other.join(' and ')} -> ${one.version}`)
  // The storage packages share one program, which runs beside the page's thread.
  const shared = all.filter((one) => one.program === undefined)
  const own = all.filter((one) => one.program !== undefined)
  const parts = [
    ...(own.length === 0 ? [] : [`${own.map((one) => `${one.name} (${sizeOf(one.bytes)})`).join(' and ')} as WebAssembly on its own thread`]),
    ...(shared.length === 0 ? [] : [`${shared.map((one) => one.name).join(' and ')} through bare.wasm (${sizeOf(shared[0].bytes)}, started when first used)`])
  ]
  return `${name}: the page runs ${parts.join(', and ')}${other.length === 0 ? '' : `, with the JavaScript of the same version: ${other.join(', ')}`}`
}
export const noShim = 'the page loads rocksdb-native or fs-native-extensions, which need the table of open files of the shim the site is built with, and it is not found here: install orivon-sdk in this project, of a version this package knows'
export const oldShim = (version) => `the page and a worker can each open a Corestore, and the shim ${version} numbers a file differently from the worker's program, so each refuses a folder the other made ("Invalid device file, was modified"): install an orivon-sdk that brings orivon-shim 0.17.1 or later`
export const pageAddonMajor = (name, installed, held) =>
  `the app has ${name}@${installed} and a page runs ${name}@${held}, another major version: the page runs, and the code that uses this add-on throws there. Install ${name}@${held} where it is used`
/** Why an add-on is not in the page; `users` is what usually stands on it. */
export const notInPage = (users) =>
  `it is a native add-on, and a page does not have it here. Keep what uses it${users === '' ? '' : ` (${users})`} in the app's Bare worker, and start that with PearRuntime.run(entrypoint, args)`
export const updaterInPage = (line) =>
  `makes a new PearRuntime() at line ${String(line)}, which throws in a page: its updater, its Corestore and its Hyperswarm belong in the worker, and Orivon updates the app itself. PearRuntime.run(entrypoint, args) starts the worker without one`
/** A `bind` list that holds fewer ports than the page's sockets may need. */
export const pageFewPorts = (count, punched) =>
  `"net.udp.bind" lists ${counted(count, 'port')}, and each socket of the page takes one: HyperDHT opens two${count < 2 ? ', so it cannot start here ("address already in use")' : ''}, and up to ${String(punched)} more for a moment to get through some routers. List a wider range, as "49152-65535", or leave "bind" out`

export const mediaUnfetched = (file, url, reason) =>
  `the app uses pictures, sound or video, whose program is not in this package and could not be fetched: ${reason}. Connect to the network and build again, or download ${url} and put ${file} beside the project's package.json`
export const mediaHash = (file, from, said, pinned) => `${from} is not the ${file} this release pins: its sha256 is ${said} and not ${pinned}. Delete that copy, or download the file again`
export const mediaChosen = (program, addons, name = NAME) => `${name}: the app asks for ${addons.join(', ')}, which ${program} holds, so the site gets that program instead of bare.wasm`
