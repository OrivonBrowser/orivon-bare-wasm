// @ts-check
// What a worker needs of UDP: peers, where its files load a package that stands on `udx-native` (the sockets of Hyperswarm,
// HyperDHT and what is built on them), and discovery on the local network, where they load `multicast-dns`. Read from the
// package.json of each package on the way, so nothing is run.
import { existsSync } from 'node:fs'
import { dirname, join, posix } from 'node:path'
import { isFields } from './findings.js'
import { packageFields } from './linked.js'
import { readProjectFile } from './project-file.js'

const SOCKETS = 'udx-native'
const MDNS = 'multicast-dns'
/** The port multicast DNS listens on. */
const MDNS_PORT = '5353'

/** What such a worker needs: a port of its own among those a system hands out, and any peer's public address. */
export const PEERS = { bind: { network: ['49152-65535'] }, send: ['*:*'] }

const packageOf = (specifier) => specifier.split('/').slice(0, specifier.startsWith('@') ? 2 : 1).join('/')

/** The folder of the package `name` as Node finds it from the folder `from`. */
function installed (name, from) {
  for (let dir = from; ; dir = dirname(dir)) {
    const found = join(dir, 'node_modules', name)
    if (existsSync(join(found, 'package.json'))) return found
    if (dirname(dir) === dir) return undefined
  }
}

/** The packages the project's own files reached from `workers` load, each with the folder it is asked from. */
function asked (dir, workers, sources) {
  const byPath = new Map(sources.map((source) => [source.path, source]))
  const seen = new Set()
  const queue = [...workers]
  const found = []
  for (let path = queue.pop(); path !== undefined; path = queue.pop()) {
    if (seen.has(path)) continue
    seen.add(path)
    const source = byPath.get(path)
    // A worker that is a file of an installed package asks for what that package lists.
    if (source === undefined) found.push(...ownDependencies(dir, path))
    for (const load of source?.loads ?? []) {
      if (load.file !== undefined) queue.push(load.file)
      else if (!/^([a-z][a-z0-9+.-]*:|[./#])/i.test(load.specifier)) found.push({ name: packageOf(load.specifier), from: join(dir, posix.dirname(path)) })
    }
  }
  return found
}

const dependenciesOf = (folder) => {
  const { dependencies, optionalDependencies } = packageFields(folder)
  return Object.keys({ ...(isFields(optionalDependencies) ? optionalDependencies : {}), ...(isFields(dependencies) ? dependencies : {}) }).map((name) => ({ name, from: folder }))
}

function ownDependencies (dir, path) {
  for (let folder = dirname(join(dir, path)); folder.startsWith(dir); folder = dirname(folder)) {
    if (existsSync(join(folder, 'package.json'))) return dependenciesOf(folder)
  }
  return []
}

/** Which of `wanted` the workers reach. */
function reached (dir, workers, sources, wanted) {
  const found = new Set()
  const seen = new Set()
  const queue = asked(dir, workers, sources)
  for (let one = queue.pop(); one !== undefined && found.size < wanted.length; one = queue.pop()) {
    if (wanted.includes(one.name)) found.add(one.name)
    const folder = installed(one.name, one.from)
    if (folder === undefined || seen.has(folder)) continue
    seen.add(folder)
    queue.push(...dependenciesOf(folder))
  }
  return found
}

/** What `workers` need of UDP and orivon.json does not write itself: a member it writes, `bind`, `send` or `discovery`, is the developer's whole. */
export function udpFor (dir, workers, sources) {
  const net = readProjectFile(dir).capabilities?.net
  const written = isFields(net) && Object.hasOwn(net, 'udp') ? net.udp : {}
  if (!isFields(written) || workers.length === 0) return {}
  const found = reached(dir, workers, sources, [SOCKETS, MDNS])
  const peers = found.has(SOCKETS)
  const mdns = found.has(MDNS)
  const wanted = {
    ...(peers || mdns ? { bind: { network: [...(mdns ? [MDNS_PORT] : []), ...(peers ? PEERS.bind.network : [])] } } : {}),
    ...(peers ? { send: PEERS.send } : {}),
    ...(mdns ? { discovery: true } : {})
  }
  const udp = Object.fromEntries(Object.entries(wanted).filter(([member]) => !Object.hasOwn(written, member)))
  return Object.keys(udp).length === 0 ? {} : { udp }
}
