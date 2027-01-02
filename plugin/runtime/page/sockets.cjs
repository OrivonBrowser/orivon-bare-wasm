// The UDP sockets of the page's add-ons, over the page's `dgram`. An add-on binds, sends and closes as a system lets it: in the call, and for good. A
// page's socket opens some time after its bind, hands what it is given to the browser a little later, closes ahead of what it still has, and may be
// ended by the browser. This is what stands between.
'use strict'

/** A port held by another program is rare among those a system hands out: past this many tries, something else refuses. */
const PICKS = 16
/** A socket that the browser ends again within the first is tried this many times. */
const SHORT_MS = 2000
const SHORT_LIVES = 5
const LINUX_BUFFER = 212992

/** By port, in this whole page, whichever add-on asked: who has it, who is not open there yet, and who is closed but not gone from it. */
const held = new Map()
const opening = new Map()
const leaving = new Map()

const removeOwn = (map, port, one) => { if (map.get(port) === one) map.delete(port) }

/** 0, or the name of what went wrong. */
function attempt (call) {
  try {
    call()
    return 0
  } catch (error) {
    return error?.info?.code ?? error?.code ?? 'EINVAL'
  }
}

/**
 * @typedef {{
 *   sockets: any, later: boolean, ports: number[][],
 *   receive: (socket: number, data: Uint8Array, from: { address: string, port: number }) => void,
 *   moved: (socket: number, port: number) => void,
 *   lost: (socket: number, error: Error) => void
 * }} Page `later`: a socket is open only some time after its bind. `moved`: it is on another port than was answered. `lost`: it is no more.
 */

class PageSocket {
  /** @param {Page} page */
  constructor (page, id, options, address) {
    this.page = page
    this.id = id
    this.options = options
    this.address = address
    this.port = 0
    this.asked = 0
    this.socket = undefined
    /** What waits for it to be open, in order; undefined while it is. */
    this.waiting = undefined
    /** What the app set, to be set again on a socket that takes the place of one the browser ended. */
    this.settings = new Map()
    this.sizes = { receive: undefined, send: undefined }
    this.ttl = 0
    this.picks = 0
    this.openedAt = 0
    this.shortLives = 0
    /** Datagrams that are on their way to the browser, and those that wait for another socket of the page to open. */
    this.outgoing = 0
    this.deferred = 0
    this.ending = false
    this.closed = false
    this.dead = false
    this.after = []
  }

  /** The port, or the name of the error. */
  bind (asked) {
    if (!this.page.later) return this.bindNow(asked)
    this.asked = asked
    if (asked !== 0 && held.has(asked) && this.options.reuseAddr !== true) return 'EADDRINUSE'
    this.port = asked !== 0 ? asked : this.pick()
    if (this.port === 0) return 'EADDRINUSE'
    this.waiting = []
    this.open()
    return this.port
  }

  /** Where a bind opens the socket in the call, as in Node. */
  bindNow (port) {
    let failed
    const socket = this.socket = this.make()
    socket.on('error', (error) => { failed ??= error })
    socket.bind({ port, address: this.address, exclusive: true })
    if (failed === undefined) return this.port = socket.address().port
    attempt(() => { socket.close() })
    return failed.code
  }

  make () {
    const socket = this.page.sockets.createSocket(this.options)
    socket.on('message', (data, from) => { if (this.socket === socket && !this.ending) this.page.receive(this.id, data, from) })
    this.sent = () => {
      // Of a socket that is not this one's any more: it was told of all of them at once.
      if (this.socket !== socket) return
      this.outgoing--
      this.settle()
    }
    return socket
  }

  pick () {
    const { ports } = this.page
    const room = ports.reduce((sum, [from, to]) => sum + to - from + 1, 0)
    for (let tries = 0; tries < 64; tries++) {
      let at = Math.floor(Math.random() * room)
      const [from] = ports.find(([from, to]) => { if (at <= to - from) return true; at -= to - from + 1; return false })
      if (!held.has(from + at) && !leaving.has(from + at)) return from + at
    }
    return 0
  }

  /** Asks the page for the port. One that was given up a moment ago is asked for once it is free. */
  open () {
    if (!this.ending) held.set(this.port, this)
    opening.set(this.port, this)
    const before = leaving.get(this.port)
    if (before !== undefined && before !== this) return void before.after.push(() => { this.open() })
    const socket = this.socket = this.make()
    socket.on('listening', () => { if (this.socket === socket) this.opened() })
    socket.on('error', (error) => {
      if (this.socket !== socket || this.closed) return
      if (this.waiting === undefined) this.ended(error)
      else this.refused(error)
    })
    socket.bind({ port: this.port, address: this.address })
  }

  opened () {
    const again = this.openedAt !== 0
    this.openedAt = Date.now()
    this.ttl = 0
    if (again) for (const call of this.settings.values()) attempt(() => { call(this.socket) })
    this.flush()
  }

  /** Does what waited, and goes on without waiting. */
  flush () {
    const { waiting } = this
    this.waiting = undefined
    removeOwn(opening, this.port, this)
    for (const call of waiting ?? []) call()
    this.settle()
  }

  /** The page does not give the port. */
  refused (error) {
    this.drop()
    if (this.ending) return this.giveUp()
    if (error.code === 'EADDRINUSE' && ++this.picks < PICKS) {
      const port = this.pick()
      if (port !== 0) {
        // Nobody waits for a number nobody named; a port that peers know is another matter.
        if (this.asked !== 0 || this.openedAt !== 0) console.warn(`udx-native: port ${this.port} is held by another program, so this socket is on port ${port}.`)
        this.letGo()
        this.port = port
        this.page.moved(this.id, port)
        this.open()
        return
      }
    }
    this.lose(error)
  }

  /**
   * The browser ended an open socket: the person took the permission back, the system failed it, or the way to it fell silent. libudx knows no such end.
   * Another one on the same port is the same socket to every peer, and what was lost meanwhile is sent again as any lost packet is.
   */
  ended (error) {
    this.shortLives = Date.now() - this.openedAt < SHORT_MS ? this.shortLives + 1 : 0
    const old = this.socket
    this.socket = undefined
    this.outgoing = 0
    this.waiting = []
    this.picks = 0
    opening.set(this.port, this)
    const go = () => {
      if (this.ending) this.giveUp()
      else if (this.shortLives >= SHORT_LIVES) this.lose(error)
      else this.open()
    }
    if (attempt(() => { old.close(go) }) !== 0) go()
  }

  /** There is no socket and will be none. What it is given is dropped. */
  lose (error) {
    this.letGo()
    this.dead = true
    console.error(`udx-native: no socket on port ${this.port}, so nothing is sent from it and nothing arrives: ${error.message}`)
    this.page.lost(this.id, error)
    this.flush()
  }

  /** Closed before it was open, and it will not open. */
  giveUp () {
    this.dead = true
    this.flush()
  }

  /** Lets go of the page's socket, which never opened. */
  drop () {
    const old = this.socket
    this.socket = undefined
    if (old !== undefined) attempt(() => { old.close() })
  }

  letGo () {
    removeOwn(held, this.port, this)
    removeOwn(opening, this.port, this)
  }

  /** @param {{ data: Uint8Array, port: number, address: string, ttl: number }} message */
  send (message) {
    if (this.dead || this.closed) return
    if (this.waiting !== undefined) return void this.waiting.push(() => { this.send(message) })
    // A program's two sockets may talk from the moment both are bound: what is for one that is still opening waits for it.
    const other = opening.get(message.port)
    if (other?.waiting !== undefined && other !== this) {
      this.deferred++
      other.waiting.push(() => {
        this.deferred--
        this.send(message)
        this.settle()
      })
      return
    }
    const { socket } = this
    const { data, port, address, ttl } = message
    // No such address, as port 0, which a peer may name: a system refuses it, libudx does not look at the answer, and it is lost as any datagram may be.
    if (this.ttl !== ttl && attempt(() => { socket.setTTL(ttl) }) === 0) this.ttl = ttl
    this.outgoing++
    if (attempt(() => { socket.send(data, 0, data.length, port, address, this.sent) }) !== 0) this.outgoing--
  }

  /** The app is done with it. The port is free for the app from now on; the socket goes once what it was given has left, as a system's has by then. */
  close () {
    this.ending = true
    if (!this.page.later) return void attempt(() => { this.closed = true; this.socket.close() })
    removeOwn(held, this.port, this)
    leaving.set(this.port, this)
    this.settle()
  }

  settle () {
    if (!this.ending || this.closed || this.waiting !== undefined || this.outgoing > 0 || this.deferred > 0) return
    this.closed = true
    const gone = () => {
      removeOwn(leaving, this.port, this)
      for (const call of this.after.splice(0)) call()
    }
    if (this.socket === undefined || attempt(() => { this.socket.close(gone) }) !== 0) gone()
  }

  /** Sets something of the socket, now or once it is open, and again on one that takes its place. */
  set (key, call) {
    if (this.dead) return 'EBADF'
    this.settings.set(key, call)
    if (this.waiting !== undefined) {
      this.waiting.push(() => { if (!this.dead) attempt(() => { call(this.socket) }) })
      return 0
    }
    const answer = attempt(() => { call(this.socket) })
    if (answer !== 0) this.settings.delete(key)
    return answer
  }

  /** `value` 0 reads it. A page's socket has no such buffers: what is set is what is read. */
  bufferSize (receiving, value) {
    const what = receiving ? 'receive' : 'send'
    const member = receiving ? 'RecvBufferSize' : 'SendBufferSize'
    if (value !== 0) {
      this.sizes[what] = value
      return this.set(what, (socket) => { socket[`set${member}`](value) })
    }
    if (this.waiting !== undefined || this.dead) return this.sizes[what] ?? LINUX_BUFFER
    let size = 0
    return attempt(() => { size = this.socket[`get${member}`]() }) || size
  }

  membership (group, address, source, join) {
    const args = [...(source === undefined ? [] : [source]), group, ...(address === undefined ? [] : [address])]
    const kind = `${source === undefined ? '' : 'SourceSpecific'}Membership`
    const key = `member ${args.join(' ')}`
    const answer = this.set(key, (socket) => { socket[`${join ? 'add' : 'drop'}${kind}`](...args) })
    if (!join) this.settings.delete(key)
    return answer
  }
}

module.exports = { PageSocket }
