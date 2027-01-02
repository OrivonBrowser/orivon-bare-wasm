// @ts-check
// The servers a worker's own files connect to and the ports they open over TCP, where the call writes them: with Bare's network packages a TLS or HTTPS connection
// is the program's own, over TCP, so `net.tcp` is what each asks for. One that is worked out as the worker runs is a line of the file, for the developer to name, and
// so is a UDP socket, whose peers a call seldom writes.
import { maskCode } from './code.js'

/** Bare's network packages, each with the port a request goes to that names none. */
export const PACKAGES = { 'bare-fetch': undefined, 'bare-http1': '80', 'bare-https': '443', 'bare-net': undefined, 'bare-tcp': undefined, 'bare-tls': undefined, 'bare-ws': '80' }
const CONNECTS = new Set(['fetch', 'request', 'get', 'connect', 'createConnection'])
/** What is made first and connected by a call of its own. */
const MAKES = new Set(['Socket', 'TLSSocket', 'ClientRequest', 'Agent'])
const LISTENS = new Set(['createServer', 'Server'])
/** The ports a system hands out for port 0. */
const FREE = '49152-65535'
const DEFAULT_PORTS = { 'http:': '80', 'https:': '443', 'ws:': '80', 'wss:': '443' }
const THIS_DEVICE = new Set(['localhost', '127.0.0.1', '::1'])
const EVERY_INTERFACE = new Set(['0.0.0.0', '::'])

const packageOf = (specifier) => specifier.split('/')[0]

/** The text from `at` to the bracket that closes the one before it, split at its commas: each part with where it starts. */
function partsFrom (code, at) {
  const parts = []
  let from = at
  let depth = 0
  for (let end = at; end < code.length; end += 1) {
    const char = code[end]
    if (depth === 0 && ',)}]'.includes(char)) {
      const text = code.slice(from, end)
      if (text.trim() !== '') parts.push({ text: text.trim(), at: from + text.length - text.trimStart().length })
      from = end + 1
      if (char !== ',') break
    } else if ('([{'.includes(char)) depth += 1
    else if (')]}'.includes(char)) depth -= 1
  }
  return parts
}

/** What a file loads from `packages`, by the name it gives it: a whole package, or a member of it. */
function namesOf (code, strings, packages) {
  const names = new Map()
  const known = (at) => { const name = packageOf(strings[Number(at)]); return Object.hasOwn(packages, name) ? name : undefined }
  for (const [, one, first, other, second] of code.matchAll(/\b(?:const|let|var)\s+([\w$]+)\s*=\s*require\s*\(\s*"(\d+)"\s*\)(?!\s*[.([])|\bimport\s+(?:\*\s*as\s+)?([\w$]+)\s+from\s*"(\d+)"/g)) {
    const from = known(first ?? second)
    if (from !== undefined) names.set(one ?? other, { from })
  }
  for (const [, one, first, other, second] of code.matchAll(/\{([^{}]*)\}\s*=\s*require\s*\(\s*"(\d+)"|\bimport\s*(?:[\w$]+\s*,\s*)?\{([^{}]*)\}\s*from\s*"(\d+)"/g)) {
    const from = known(first ?? second)
    if (from === undefined) continue
    for (const written of (one ?? other).split(',')) {
      const [member, name = member] = written.split(/:|\bas\b/).map((part) => part.trim())
      if (member !== '') names.set(name, { from, member })
    }
  }
  return names
}

/**
 * @param {string} text a file of the worker
 * @returns {{ connect: string[], local: string[], network: string[], unread: { line: number, kind: 'connect' | 'listen' | 'datagram' }[] }} `host:port`, and ports
 */
export function addressesIn (text) {
  const found = { connect: new Set(), local: new Set(), network: new Set() }
  const { code, strings, heads } = maskCode(text)
  const names = namesOf(code, strings, PACKAGES)
  const udp = namesOf(code, strings, { 'bare-dgram': undefined })
  const isGlobal = strings.some((one) => one === 'bare-fetch/global')
  const unread = []
  const miss = (kind, at) => { unread.push({ line: code.slice(0, at).split('\n').length, kind }) }

  /** A value as the code writes it: a text, a number, the start of a text that goes on, or undefined. */
  const valueOf = ({ text: written, at }) => {
    const string = /^"(\d+)"(\s*\+)?/.exec(written)
    if (string !== null) return string[2] !== undefined ? { head: strings[Number(string[1])] } : string[0] === written ? { value: strings[Number(string[1])] } : undefined
    if (written.startsWith('`')) return { head: heads.get(at) ?? '' }
    return /^\d+$/.test(written) ? { value: written } : undefined
  }
  const serverOf = (given) => {
    const whole = given?.value ?? /^(?:https?|wss?):\/\/[^/?#]+[/?#]/i.exec(given?.head ?? '')?.[0]
    if (whole === undefined || !URL.canParse(whole)) return undefined
    const { protocol, hostname, port } = new URL(whole)
    return Object.hasOwn(DEFAULT_PORTS, protocol) && hostname !== '' ? `${hostname}:${port || DEFAULT_PORTS[protocol]}` : undefined
  }
  const pattern = (host, port) => `${host.includes(':') ? `[${host}]` : host}:${port}`.toLowerCase()
  /** The members an object written out has, or undefined for one that takes others in. */
  const membersOf = ({ text: written, at }) => {
    if (!written.startsWith('{')) return undefined
    const members = {}
    for (const part of partsFrom(code, at + 1)) {
      const [, key, rest] = /^(?:"\d+"|([\w$]+))\s*:\s*([\s\S]+)$/.exec(part.text) ?? []
      if (part.text.startsWith('...')) return undefined
      if (key !== undefined) members[key] = valueOf({ text: rest, at: part.at + part.text.length - rest.length }) ?? {}
      else if (/^[\w$]+$/.test(part.text)) members[part.text] = {}
    }
    return members
  }
  /** The host and port of a list of options; `{}` stands for one that is not written. */
  const placeOf = (members, port) => {
    const host = members.hostname ?? members.host ?? { value: 'localhost' }
    const given = members.port ?? (port === undefined ? {} : { value: port })
    return host.value === undefined || given.value === undefined ? undefined : { host: host.value, port: given.value }
  }

  const connect = (at, server) => { if (server === undefined) miss('connect', at); else found.connect.add(server) }
  const listen = (at, place) => {
    const host = place?.host.toLowerCase()
    if (place === undefined || !(THIS_DEVICE.has(host) || EVERY_INTERFACE.has(host))) miss('listen', at)
    else found[THIS_DEVICE.has(host) ? 'local' : 'network'].add(Number(place.port) === 0 ? FREE : place.port)
  }

  /** What a call of `member` of `from` asks for; false where it says nothing by itself. */
  const call = (from, member, at, args) => {
    const [first, second] = args
    const members = first === undefined ? undefined : membersOf(first)
    if (member === 'fetch' || member === 'request' || member === 'get') {
      const place = members === undefined ? undefined : placeOf(members, PACKAGES[from])
      connect(at, members === undefined ? first && serverOf(valueOf(first)) : place && pattern(place.host, place.port))
    } else if (member === 'Socket' && from === 'bare-ws') {
      const place = members === undefined ? undefined : placeOf(members, members.secure === undefined ? '80' : undefined)
      connect(at, members === undefined ? first && serverOf(valueOf(first)) : place && pattern(place.host, place.port))
    } else if (member === 'Server' && from === 'bare-ws') {
      // One over a server of the file's own opens that one's port.
      if (members?.server === undefined) listen(at, members === undefined ? undefined : placeOf(members, '0'))
    } else if (member === 'connect' || member === 'createConnection') {
      const port = first === undefined ? undefined : valueOf(first)?.value
      // A path is a pipe's.
      if (port !== undefined && !/^\d+$/.test(port)) return true
      const host = second === undefined || /=>|^function\b/.test(second.text) ? 'localhost' : valueOf(second)?.value ?? (second.text.startsWith('{') ? 'localhost' : undefined)
      const place = members === undefined ? (port === undefined || host === undefined ? undefined : { host, port }) : placeOf(members)
      connect(at, place && pattern(place.host, place.port))
    } else return false
    return true
  }

  // What is called by a name, by a member of one, or right at its `require`.
  const handled = new Set()
  for (const match of code.matchAll(/(?<![\w$.])(?:require\s*\(\s*"(\d+)"\s*\)|([\w$]+))(?:\s*(?:\?\.|\.)\s*([\w$]+))?\s*\(/g)) {
    const [whole, at, name, member] = match
    const named = at === undefined ? names.get(name) : Object.hasOwn(PACKAGES, packageOf(strings[Number(at)])) ? { from: packageOf(strings[Number(at)]) } : undefined
    const from = named?.from ?? (isGlobal && name === 'fetch' ? 'bare-fetch' : undefined)
    if (from === undefined) continue
    const what = named?.member ?? member ?? (from === 'bare-fetch' ? 'fetch' : undefined)
    if (what !== undefined && call(from, what, match.index, partsFrom(code, match.index + whole.length))) handled.add(match.index)
  }

  /** Where the file first makes a server, or a socket, of which no call was read yet. */
  let server
  let socket
  for (const match of code.matchAll(/(?<![\w$.])(?:require\s*\(\s*"(\d+)"\s*\)|([\w$]+))(?:\s*(?:\?\.|\.)\s*([\w$]+))?/g)) {
    const named = match[1] === undefined ? names.get(match[2]) : Object.hasOwn(PACKAGES, packageOf(strings[Number(match[1])])) && match[3] !== undefined ? { from: packageOf(strings[Number(match[1])]) } : undefined
    if (named === undefined || handled.has(match.index) || /\b(?:const|let|var|import|as)\s*$/.test(code.slice(0, match.index)) || insideNames(code, match.index)) continue
    const member = named.member ?? match[3]
    if (member !== undefined && LISTENS.has(member)) server ??= match.index
    else if (member !== undefined && MAKES.has(member)) socket ??= match.index
    // A package handed on whole, or what connects handed on.
    else if (member === undefined || CONNECTS.has(member)) miss('connect', match.index)
  }

  // The method of a socket or a server, whatever it is called.
  let connected = false
  let listening = false
  const isFunction = (one) => one !== undefined && /=>|^function\b/.test(one.text)
  for (const match of code.matchAll(/(?:(?<![\w$.])([\w$]+))?\s*\.\s*(connect|listen)\s*\(/g)) {
    if (names.has(match[1]) && names.get(match[1]).member === undefined) continue
    const at = match.index + match[0].search(/\S/)
    const args = partsFrom(code, match.index + match[0].length)
    const [first, second] = args
    const members = first === undefined ? undefined : membersOf(first)
    if (match[2] === 'connect') {
      if (socket !== undefined) connected = call('bare-tcp', 'connect', at, args)
    } else if (server !== undefined) {
      listening = true
      if (members !== undefined) {
        if (members.path === undefined) listen(at, placeOf(members, '0'))
        continue
      }
      const port = first === undefined || isFunction(first) ? '0' : valueOf(first)?.value
      const host = second === undefined || isFunction(first) || isFunction(second) ? 'localhost' : valueOf(second)?.value
      // A path is a pipe's.
      if (port === undefined || /^\d+$/.test(port)) listen(at, port === undefined || host === undefined ? undefined : { host, port })
    }
  }
  if (socket !== undefined && !connected) miss('connect', socket)
  const datagrams = [...code.matchAll(/(?<![\w$.])(?:([\w$]+)\s*\.\s*)?(createSocket|Socket)\s*\(/g)].find((match) => { const named = udp.get(match[1] ?? match[2]); return named !== undefined && (match[1] === undefined ? named.member : named.member === undefined) })
  if (datagrams !== undefined) miss('datagram', datagrams.index)
  if (server !== undefined && !listening) miss('listen', server)
  return { connect: [...found.connect].sort(), local: [...found.local].sort(), network: [...found.network].sort(), unread: unread.sort((a, b) => a.line - b.line) }
}

/** Whether `at` is among the names a file takes out of a package: `{ request } = require(...)`. */
function insideNames (code, at) {
  const open = code.lastIndexOf('{', at)
  return open > code.lastIndexOf('}', at - 1) && /^\{[^{}]*\}\s*(?:=\s*require\s*\(|from\b)/.test(code.slice(open))
}
