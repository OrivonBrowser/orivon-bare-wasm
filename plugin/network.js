// @ts-check
// What a worker needs of UDP: peers, where its files load a package that stands on `udx-native` (the sockets of Hyperswarm,
// HyperDHT and what is built on them), and discovery on the local network, where they load `multicast-dns`. Read from the
// package.json of each package on the way, so nothing is run. What it needs of TCP is read from its own files (`addresses.js`).
import { existsSync, readFileSync, readdirSync, realpathSync } from 'node:fs'
import { dirname, join, posix } from 'node:path'
import { addressesIn } from './addresses.js'
import { asksInTry } from './code.js'
import { isFields, warning } from './findings.js'
import { packageFields } from './linked.js'
import { readProjectFile } from './project-file.js'
import * as words from './words.js'

const SOCKETS = 'udx-native'
const MDNS = 'multicast-dns'
/** The port multicast DNS listens on. */
const MDNS_PORT = '5353'

/**
 * What such a worker needs: a port of its own among those a system hands out, any peer's public address, and peers on the same network, whose ports
 * are the ones their system hands out, which on Linux start lower.
 */
export const PEERS = { bind: { network: ['49152-65535'] }, send: ['*:*'], sendLan: ['32768-65535'] }

const packageOf = (specifier) => specifier.split('/').slice(0, specifier.startsWith('@') ? 2 : 1).join('/')

/** The folder of the package `name` as Node finds it from the folder `from`: the real one, as pnpm has a package's own dependencies beside that and not beside the link. */
function installed (name, from) {
  for (let dir = from; ; dir = dirname(dir)) {
    const found = join(dir, 'node_modules', name)
    if (existsSync(join(found, 'package.json'))) return realpathSync(found)
    if (dirname(dir) === dir) return undefined
  }
}

/** The project's own files reached from `workers` by loads, with the source of each that is one. */
function ownFiles (workers, sources) {
  const byPath = new Map(sources.map((source) => [source.path, source]))
  const found = new Map()
  const queue = [...workers]
  for (let path = queue.pop(); path !== undefined; path = queue.pop()) {
    if (found.has(path)) continue
    found.set(path, byPath.get(path))
    for (const load of byPath.get(path)?.loads ?? []) if (load.file !== undefined) queue.push(load.file)
  }
  return found
}

/** The packages the project's own files reached from `workers` load, each with the folder it is asked from. */
function asked (dir, workers, sources) {
  const found = []
  for (const [path, source] of ownFiles(workers, sources)) {
    // A worker that is a file of an installed package asks for what that package lists.
    if (source === undefined && path.split('/').includes('node_modules')) found.push(...ownDependencies(dir, path))
    for (const load of source?.loads ?? []) {
      if (load.file === undefined && !/^([a-z][a-z0-9+.-]*:|[./#])/i.test(load.specifier)) found.push({ name: packageOf(load.specifier), from: join(dir, posix.dirname(path)) })
    }
  }
  return found
}

const namesIn = (fields) => (isFields(fields) ? Object.keys(fields) : [])
/** Whether a bundler gives a browser another file in place of the package's own main one, which is what asks for its optional dependencies. */
const hasOtherMain = ({ browser, main = 'index.js' }) => isFields(browser) && Object.keys(browser).some((file) => posix.normalize(file) === posix.normalize(String(main)))
/** What the package in `folder` depends on, each with where it is asked from and whether it does without; `browser`: as a plain page's bundler takes it. */
const dependenciesOf = (folder, browser = false) => {
  const fields = packageFields(folder)
  const needed = namesIn(fields.dependencies)
  const optional = browser && hasOtherMain(fields) ? [] : namesIn(fields.optionalDependencies).filter((name) => !needed.includes(name))
  return [...needed.map((name) => ({ name, from: folder, optional: false })), ...optional.map((name) => ({ name, from: folder, optional: true }))]
}

function ownDependencies (dir, path) {
  for (let folder = dirname(join(dir, path)); folder.startsWith(dir); folder = dirname(folder)) {
    if (existsSync(join(folder, 'package.json'))) return dependenciesOf(folder)
  }
  return []
}

/** The files of a package that are its own code. */
const codeOf = (folder) => readdirSync(folder, { recursive: true }).filter((file) => /\.[cm]?js$/.test(file) && !/(^|[\\/])(node_modules|tests?|examples?|prebuilds)[\\/]/.test(file)).map((file) => readFileSync(join(folder, file), 'utf8'))

/**
 * Which of `wanted` the files `workers` reach, each with the folders it is installed in where they find it. `browser`: as the bundler of a plain page follows them.
 * `answered` gives, by the name of a package the plugin has a module for, the major version from which that one is there instead: what it depends on is not followed.
 * `waited`, a set, gets the ones that everything which asks for them has a way without: it lists them as optional, or asks inside a `try`.
 */
export function reached (dir, workers, sources, wanted, { browser = false, answered = {}, waited } = {}) {
  const found = new Map()
  const seen = new Set()
  const queue = asked(dir, workers, sources)
  /** The ones something asks for that has no other way. */
  const needed = new Set()
  const judge = (name, waits) => { (waits ? waited : needed).add(name) }
  if (waited !== undefined) {
    for (const source of ownFiles(workers, sources).values()) for (const { specifier } of source?.loads ?? []) if (wanted.includes(packageOf(specifier))) judge(packageOf(specifier), asksInTry(source.text, specifier))
  }
  for (let one = queue.pop(); one !== undefined; one = queue.pop()) {
    const folder = installed(one.name, one.from)
    if (wanted.includes(one.name)) {
      found.set(one.name, new Set([...(found.get(one.name) ?? []), ...(folder === undefined ? [] : [folder])]))
      if (waited !== undefined && one.optional !== undefined) judge(one.name, one.optional || codeOf(one.from).some((text) => asksInTry(text, one.name)))
    }
    if (folder === undefined || seen.has(folder)) continue
    seen.add(folder)
    if (Object.hasOwn(answered, one.name) && Number.parseInt(packageFields(folder).version, 10) >= answered[one.name]) continue
    queue.push(...dependenciesOf(folder, browser))
  }
  for (const name of needed) waited?.delete(name)
  return found
}

/** The folders of the packages the files `files` reach that stand on the package `name`, themselves or through others, each once. */
export function standingOn (dir, files, sources, name) {
  const known = new Map()
  const stands = (folder) => {
    if (known.has(folder)) return known.get(folder)
    known.set(folder, false)
    const found = dependenciesOf(folder).map((one) => one.name === name || (installed(one.name, one.from) !== undefined && stands(installed(one.name, one.from)))).some(Boolean)
    known.set(folder, found)
    return found
  }
  for (const one of asked(dir, files, sources)) {
    const folder = installed(one.name, one.from)
    if (folder !== undefined) stands(folder)
  }
  return [...known].filter(([, found]) => found).map(([folder]) => folder)
}

/**
 * What the files `workers`, and the page's own where it has the sockets (`page`), need of UDP and orivon.json does not write itself: a member it writes,
 * `bind`, `send`, `sendLan` or `discovery`, is the developer's whole, so `"sendLan": []` asks for no device of the person's own network. One who wrote
 * where the site may send has said it for that network too, and is asked nothing more of.
 */
export function udpFor (dir, workers, sources, page = false) {
  const net = readProjectFile(dir).capabilities?.net
  const written = isFields(net) && Object.hasOwn(net, 'udp') ? net.udp : {}
  if (!isFields(written)) return {}
  // What the page's code opens through Node's own modules, as `multicast-dns` does there, the SDK finds itself.
  const found = reached(dir, workers, sources, [SOCKETS, MDNS])
  const peers = page || found.has(SOCKETS)
  const mdns = found.has(MDNS)
  const wanted = {
    ...(peers || mdns ? { bind: { network: [...(mdns ? [MDNS_PORT] : []), ...(peers ? PEERS.bind.network : [])] } } : {}),
    ...(peers ? { send: PEERS.send, ...(Object.hasOwn(written, 'send') ? {} : { sendLan: PEERS.sendLan }) } : {}),
    ...(mdns ? { discovery: true } : {})
  }
  const udp = Object.fromEntries(Object.entries(wanted).filter(([member]) => !Object.hasOwn(written, member)))
  return Object.keys(udp).length === 0 ? {} : { udp }
}

/** What orivon.json writes of `net.tcp`, by member, where a value that is no object answers for all of it, and whether it writes `net.udp` (`datagram`). */
const writtenTcp = (dir) => {
  const net = readProjectFile(dir).capabilities?.net
  const written = isFields(net) && Object.hasOwn(net, 'tcp') ? net.tcp : {}
  const datagram = isFields(net) && Object.hasOwn(net, 'udp')
  return isFields(written) ? { connect: Object.hasOwn(written, 'connect'), listen: Object.hasOwn(written, 'listen'), datagram } : { connect: true, listen: true, datagram }
}

/**
 * What the worker's own files ask of TCP (`addresses.js`), and a warning for each place only the running code knows. A member of `net.tcp` that orivon.json writes, `connect`
 * or `listen`, is the developer's answer: nothing is added to it and nothing said.
 */
export function tcpFor (dir, workers, sources) {
  const written = writtenTcp(dir)
  const all = { connect: new Set(), local: new Set(), network: new Set() }
  const findings = []
  for (const [path, source] of ownFiles(workers, sources)) {
    if (source === undefined) continue
    const found = addressesIn(source.text)
    for (const key of Object.keys(all)) for (const one of found[key]) all[key].add(one)
    for (const { line, kind } of found.unread) if (!written[kind]) findings.push(warning(path, kind === 'datagram' ? words.udpUnread(line) : words.addressUnread(line, kind)))
  }
  const listen = Object.fromEntries(['local', 'network'].filter((key) => all[key].size > 0).map((key) => [key, [...all[key]].sort()]))
  const tcp = { ...(written.connect || all.connect.size === 0 ? {} : { connect: [...all.connect].sort() }), ...(written.listen || Object.keys(listen).length === 0 ? {} : { listen }) }
  return { ...(Object.keys(tcp).length === 0 ? {} : { tcp }), findings }
}

/** Whether orivon.json says what of TCP the site asks for, both ways. */
export const answersTcp = (dir) => { const written = writtenTcp(dir); return written.connect || written.listen }
