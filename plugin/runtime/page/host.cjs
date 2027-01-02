// The page's side of page/uv/page.h: the sockets, timers, names and network cards an add-on of the page's own thread asks libuv for, over the `dgram`,
// `timers`, `dns` and `os` of the page's Node.
//
// A bind has to answer a port in the call that asks for it, and a page opens its sockets later. So a bind of port 0 picks a port, out of those the site
// may open, and the page is asked for that one (sockets.cjs).
'use strict'

const dgram = require('dgram')
const dns = require('dns')
const os = require('os')
const { setImmediate } = require('timers')
const { Memory } = require('./memory.cjs')
const { PageSocket } = require('./sockets.cjs')

// page_datagram_t and page_interface_t.
const SOCKET = 0
const LENGTH = 4
const PORT = 8
const FAMILY = 10
const TTL = 12
const ADDRESS = 16
const DATA = 32

/** The ports a system hands out by itself, which the plugin asks for. */
const PORTS = [[49152, 65535]]
/** Addresses are written and read as text for every datagram, and a page talks with few at a time. */
const REMEMBERED = 4096

const same = (address, options, done) => { done(null, address, options.family ?? options) }

/** Whether a socket of this page is open only some time after its bind. */
const opensLater = () => typeof globalThis.orivon?.net?.udpBind === 'function'

function v6Text (bytes, at) {
  const groups = []
  for (let i = 0; i < 16; i += 2) groups.push((bytes[at + i] << 8 | bytes[at + i + 1]).toString(16))
  return groups.join(':')
}

const isMapped = (bytes, at) => {
  for (let i = 0; i < 10; i++) if (bytes[at + i] !== 0) return false
  return bytes[at + 10] === 0xff && bytes[at + 11] === 0xff
}

const v4Text = (bytes, at) => `${bytes[at]}.${bytes[at + 1]}.${bytes[at + 2]}.${bytes[at + 3]}`

/** The 4 or 16 bytes of an address as `dgram`, `dns` and `os` write it. */
function addressBytes (text) {
  if (!text.includes(':')) return Uint8Array.from(text.split('.'), Number)
  const bare = text.split('%')[0]
  const bytes = new Uint8Array(16)
  const last = bare.lastIndexOf(':')
  const words = bare.includes('.')
    ? `${bare.slice(0, last)}:${addressBytes(bare.slice(last + 1)).reduce((out, byte, i) => out + (i === 2 ? ':' : '') + byte.toString(16).padStart(2, '0'), '')}`
    : bare
  const [head, tail] = words.split('::')
  const groups = (part) => part === undefined || part === '' ? [] : part.split(':').map((group) => parseInt(group, 16))
  const from = groups(head)
  const to = groups(tail)
  const all = tail === undefined ? from : [...from, ...new Array(8 - from.length - to.length).fill(0), ...to]
  all.forEach((group, i) => { bytes[2 * i] = group >> 8; bytes[2 * i + 1] = group & 0xff })
  return bytes
}

/** A map that forgets everything once it holds `REMEMBERED`. */
const remembered = (make) => {
  const known = new Map()
  return (key, ...rest) => {
    let found = known.get(key)
    if (found === undefined) {
      if (known.size >= REMEMBERED) known.clear()
      found = make(key, ...rest)
      known.set(key, found)
    }
    return found
  }
}

/**
 * Connects the add-on `addon` to the page.
 * @param {{ page: (functions: object) => any }} addon
 * @param {{ bound?: (socket: number) => void } & Partial<import('./sockets.cjs').Page>} [given] `bound`: a socket that is being bound has this number
 */
function connect (addon, { ports = PORTS, bound = ignore, moved = ignore, lost = ignore, later = opensLater(), sockets = dgram } = {}) {
  /** The add-on's sockets by its number for each. */
  const open = new Map()
  let timer

  const wakeAfter = (ms) => {
    clearTimeout(timer)
    timer = ms < 0 ? undefined : setTimeout(() => { native.turn(true) }, ms)
  }

  const bytesOf = remembered(addressBytes)
  const textOf4 = remembered((key) => `${key >>> 24}.${key >>> 16 & 255}.${key >>> 8 & 255}.${key & 255}`)
  const textOf6 = remembered((key, bytes, at) => isMapped(bytes, at) ? `::ffff:${v4Text(bytes, at + 12)}` : v6Text(bytes, at))

  /** The address in page_datagram. */
  const readAddress = (view) => {
    const at = datagram + ADDRESS
    if (view.getUint16(datagram + FAMILY, true) === 4) return textOf4(view.getUint32(at))
    return textOf6(`${view.getUint32(at)} ${view.getUint32(at + 4)} ${view.getUint32(at + 8)} ${view.getUint32(at + 12)}`, memory.all, at)
  }

  const writeAddress = (text) => {
    const bytes = bytesOf(text)
    memory.view.setUint16(datagram + FAMILY, bytes.length === 4 ? 4 : 6, true)
    memory.all.set(bytes, datagram + ADDRESS)
  }

  const receive = (id, data, rinfo) => {
    const view = memory.view
    view.setUint32(datagram + SOCKET, id, true)
    view.setUint32(datagram + LENGTH, data.length, true)
    view.setUint16(datagram + PORT, rinfo.port, true)
    writeAddress(rinfo.address)
    memory.all.set(data, datagram + DATA)
    native.receive()
  }

  const page = { ports, moved, lost, later, sockets, receive }

  const host = {
    wake: () => { setImmediate(() => { native.turn(false) }) },
    wakeAfter,
    uncaught: (error) => { setImmediate(() => { throw error }) },

    bind (id, ipv6Only, reuseAddr) {
      const view = memory.view
      const asked = view.getUint16(datagram + PORT, true)
      const type = view.getUint16(datagram + FAMILY, true) === 6 ? 'udp6' : 'udp4'
      const one = new PageSocket(page, id, { type, ipv6Only, reuseAddr, lookup: same }, readAddress(view))
      // It may be told to move before this returns.
      bound(id)
      const answer = one.bind(asked)
      if (typeof answer === 'number') open.set(id, one)
      return answer
    },

    send () {
      const view = memory.view
      const length = view.getUint32(datagram + LENGTH, true)
      open.get(view.getUint32(datagram + SOCKET, true)).send({
        // The socket keeps it for as long as it likes.
        data: Buffer.from(memory.all.subarray(datagram + DATA, datagram + DATA + length)),
        port: view.getUint16(datagram + PORT, true),
        address: readAddress(view),
        ttl: view.getUint32(datagram + TTL, true)
      })
    },

    close (id) {
      open.get(id).close()
      open.delete(id)
    },

    bufferSize: (id, receiving, value) => open.get(id).bufferSize(receiving, value),
    membership: (id, group, address, source, join) => open.get(id).membership(group, address, source, join),
    multicastLoop: (id, on) => open.get(id).set('loop', (socket) => { socket.setMulticastLoopback(on) }),
    multicastInterface: (id, address) => open.get(id).set('interface', (socket) => { socket.setMulticastInterface(address) }),

    /** Writes page_interface_t records, `size` bytes each, and answers how many. */
    interfaces (most, size) {
      let count = 0
      const { all, view } = memory
      for (const [name, addresses] of Object.entries(os.networkInterfaces())) {
        for (const one of addresses ?? []) {
          if (count === most) return count
          const at = datagram + DATA + count++ * size
          all.fill(0, at, at + size)
          const family = one.family === 'IPv6' || one.family === 6 ? 6 : 4
          all[at] = family
          all[at + 1] = one.internal ? 1 : 0
          all.set(Uint8Array.from((one.mac ?? '').split(':').slice(0, 6), (byte) => parseInt(byte, 16) || 0), at + 2)
          all.set(addressBytes(one.address), at + 8)
          all.set(addressBytes(one.netmask ?? (family === 6 ? '::' : '0.0.0.0')), at + 24)
          view.setUint32(at + 40, one.scopeid ?? 0, true)
          all.set(Buffer.from(name).subarray(0, size - 45), at + 44)
        }
      }
      return count
    },

    resolve (request, name, family) {
      dns.lookup(name, { family }, (error, address) => {
        if (error === null || error === undefined) writeAddress(address)
        native.resolved(request, error ? LOOKUP_ERRORS[error.code] ?? 'EAI_FAIL' : 0)
      })
      return 0
    }
  }

  const native = addon.page(host)
  const memory = new Memory(native)
  const { datagram } = native
  return { memory, native }
}

function ignore () {}

/** What libuv calls what Node's `dns` has its own names for. */
const LOOKUP_ERRORS = { ENOTFOUND: 'EAI_NONAME', ENODATA: 'EAI_NODATA', EAI_AGAIN: 'EAI_AGAIN', ESERVFAIL: 'EAI_AGAIN', ETIMEOUT: 'EAI_AGAIN', EACCES: 'EACCES' }

module.exports = { connect, addressBytes }
