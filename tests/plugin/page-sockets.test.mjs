// The sockets of the page's add-ons (runtime/page/sockets.cjs) over a `dgram` that does what a page's does: it opens some time after its bind, hands what it
// is given to the browser one datagram after another in later microtasks, closes ahead of what it still holds, lets its port go only when the browser
// answers, and may be ended by the browser.
import assert from 'node:assert/strict'
import { EventEmitter } from 'node:events'
import { createRequire } from 'node:module'
import { test } from 'node:test'
import { setTimeout as sleep } from 'node:timers/promises'

const require = createRequire(import.meta.url)
const { connect, addressBytes } = require('../../plugin/runtime/page/host.cjs')

const AT = 64

/** A browser: what it was asked, the ports it has, and what it answers a bind with. */
function browser () {
  const log = []
  const ports = new Set()
  const made = []
  const asked = { refuse: () => undefined }
  class Socket extends EventEmitter {
    bind ({ port }) {
      made.push(this)
      setTimeout(() => {
        const code = asked.refuse(port) ?? (ports.has(port) ? 'EADDRINUSE' : undefined)
        if (code !== undefined) return void this.emit('error', Object.assign(new Error(`bind ${code}`), { code }))
        ports.add(this.port = port)
        log.push(`open ${port}`)
        this.emit('listening')
      }, 2)
    }

    send (data, _from, _length, port, _address, sent) {
      if (port === 0) throw new RangeError('Port should be > 0 and < 65536')
      this.last = (this.last ?? Promise.resolve()).then(() => {
        if (this.ended === true) return void sent(new Error('ended'))
        if (!this.closing) log.push(`${String(data)} from ${this.port}`)
        sent(null)
      })
    }

    close (done) {
      if (this.closing) throw new Error('Not running')
      this.closing = true
      log.push(`close ${this.port}`)
      setTimeout(() => { ports.delete(this.port); done?.() }, 5)
    }

    end (code) { this.ended = true; this.emit('error', Object.assign(new Error(code), { code })) }
    setTTL () {}
    addMembership (group) { log.push(`join ${group}`) }
    dropMembership (group) { log.push(`leave ${group}`) }
    setRecvBufferSize () {}
  }
  return { log, ports, made, asked, sockets: { createSocket: () => new Socket() } }
}

/** An add-on that asks what the C side would ask, over `web`. */
function addon (web, options) {
  const memory = new Uint8Array(1 << 17)
  const view = new DataView(memory.buffer)
  const told = []
  let host
  const address = (port) => { view.setUint16(AT + 8, port, true); view.setUint16(AT + 10, 4, true); memory.set(addressBytes('10.0.0.1'), AT + 16) }
  connect({ page: (functions) => { host = functions; return { datagram: AT, memory: () => memory, turn () {}, receive () {} } } }, {
    later: true, sockets: web.sockets, moved: (id, port) => told.push(['moved', id, port]), lost: (id, error) => told.push(['lost', id, error.code]), ...options
  })
  return {
    told,
    host,
    bind (id, port = 0) { address(port); return host.bind(id, false, false) },
    send (id, text, port = 9) {
      address(port)
      view.setUint32(AT, id, true)
      view.setUint32(AT + 4, text.length, true)
      view.setUint32(AT + 12, 64, true)
      memory.set(Buffer.from(text), AT + 32)
      host.send()
    }
  }
}
const settled = async () => { await sleep(40) }

test('a datagram to port 0 is lost alone: nothing is thrown, what is behind it leaves and the socket closes', async () => {
  const web = browser()
  const page = addon(web)
  const port = page.bind(1)
  page.send(1, 'zero', 0)
  page.send(1, 'behind')
  await settled()
  page.send(1, 'zero', 0)
  page.send(1, 'late')
  page.host.close(1)
  await settled()
  assert.deepEqual(web.log, [`open ${port}`, `behind from ${port}`, `late from ${port}`, `close ${port}`])
})

test('what is sent in the turn a socket closes leaves ahead of the close', async () => {
  const web = browser()
  const page = addon(web)
  const port = page.bind(1)
  await settled()
  for (let i = 0; i < 10; i++) page.send(1, String(i))
  page.host.close(1)
  await settled()
  assert.deepEqual(web.log.slice(1), [...Array.from({ length: 10 }, (_, i) => `${i} from ${port}`), `close ${port}`])
})

test('a port that is given up is free in the same turn, and the socket that takes it opens once the browser has let it go', async () => {
  const web = browser()
  const page = addon(web)
  const port = page.bind(1)
  await settled()
  page.host.close(1)
  assert.equal(page.bind(2, port), port)
  page.send(2, 'again')
  await settled()
  assert.deepEqual(web.log, [`open ${port}`, `close ${port}`, `open ${port}`, `again from ${port}`])
  assert.deepEqual(page.told, [])
})

test('a socket the browser ends is opened again on its port, with what was set on it and what was sent meanwhile', async () => {
  const web = browser()
  const page = addon(web)
  const port = page.bind(1)
  page.host.membership(1, '239.1.1.1', undefined, undefined, true)
  page.host.membership(1, '239.1.1.2', undefined, undefined, true)
  page.host.membership(1, '239.1.1.2', undefined, undefined, false)
  await settled()
  web.log.length = 0
  web.made[0].end('ETIMEDOUT')
  page.send(1, 'meanwhile')
  await settled()
  page.send(1, 'after')
  await settled()
  assert.deepEqual(web.log, [`close ${port}`, `open ${port}`, 'join 239.1.1.1', `meanwhile from ${port}`, `after from ${port}`])
  assert.deepEqual(page.told, [])
})

test('one whose port may not be opened again is told as lost, once, and the page is told on the console', async (t) => {
  const said = t.mock.method(console, 'error', () => {})
  const web = browser()
  const page = addon(web)
  const port = page.bind(1)
  await settled()
  web.asked.refuse = () => 'EACCES'
  web.made[0].end('revoked')
  await settled()
  page.send(1, 'nowhere')
  page.host.close(1)
  await settled()
  assert.deepEqual(page.told, [['lost', 1, 'EACCES']])
  assert.equal(said.mock.calls.length, 1)
  assert.match(said.mock.calls[0].arguments[0], new RegExp(`no socket on port ${port}, so nothing is sent from it and nothing arrives: bind EACCES`))
  assert.equal(page.bind(2, port), port)
})

test('one the browser ends again and again is not opened for ever', async (t) => {
  t.mock.method(console, 'error', () => {})
  const web = browser()
  const page = addon(web)
  page.bind(1)
  await settled()
  for (let i = 0; i < 10 && page.told.length === 0; i++) { web.made.at(-1).end('ETIMEDOUT'); await settled() }
  assert.deepEqual(page.told, [['lost', 1, 'ETIMEDOUT']])
  assert.equal(web.made.length, 5)
})

test('a socket that closes before it opened, whose port is taken, moves nowhere', async () => {
  const web = browser()
  web.ports.add(50000)
  const page = addon(web)
  page.bind(1, 50000)
  page.host.close(1)
  const port = page.bind(1)
  await settled()
  assert.deepEqual(page.told, [])
  assert.deepEqual(web.log.filter((line) => line.startsWith('open')), [`open ${port}`])
})
