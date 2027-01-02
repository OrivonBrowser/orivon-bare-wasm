// The sockets of the page's add-ons (runtime/page/host.cjs) where a bind is answered before the socket is open, as in a page: over an add-on that is a
// stand-in with the memory and the calls of page/uv/napi.c, and Node's own dgram opened late.
import assert from 'node:assert/strict'
import dgram from 'node:dgram'
import { once } from 'node:events'
import { createRequire } from 'node:module'
import { test } from 'node:test'
import { setTimeout as sleep } from 'node:timers/promises'

const require = createRequire(import.meta.url)
const { connect, addressBytes } = require('../../plugin/runtime/page/host.cjs')
const later = require('../../page/tests/later-dgram.cjs')

const AT = 64
/** An add-on whose memory is a buffer: `bind`, `send` and `got` are what the C side does with page_datagram. */
function standIn (options) {
  const memory = new Uint8Array(1 << 17)
  const view = new DataView(memory.buffer)
  const got = []
  let host
  const address = (text, port) => {
    const bytes = addressBytes(text)
    view.setUint16(AT + 8, port, true)
    view.setUint16(AT + 10, bytes.length === 4 ? 4 : 6, true)
    memory.set(bytes, AT + 16)
  }
  const moved = []
  connect({
    page (functions) {
      host = functions
      return {
        datagram: AT,
        memory: () => memory,
        turn () {},
        receive () { got.push({ socket: view.getUint32(AT, true), text: Buffer.from(memory.subarray(AT + 32, AT + 32 + view.getUint32(AT + 4, true))).toString(), port: view.getUint16(AT + 8, true) }) }
      }
    }
  }, { later: true, sockets: later, moved: (socket, port) => moved.push([socket, port]), ...options })
  return {
    got,
    moved,
    host,
    bind (id, port = 0, reuse = false) { address('127.0.0.1', port); return host.bind(id, false, reuse) },
    send (id, text, port) {
      address('127.0.0.1', port)
      view.setUint32(AT, id, true)
      view.setUint32(AT + 4, text.length, true)
      view.setUint32(AT + 12, 64, true)
      memory.set(Buffer.from(text), AT + 32)
      host.send()
    }
  }
}
const until = async (check) => { for (let i = 0; i < 200 && !check(); i++) await sleep(10); assert.ok(check()) }

test('a bind of any port answers one of those the site may open at once, never one twice', async () => {
  const page = standIn({ ports: [[50000, 50002]] })
  const ports = [1, 2, 3].map((id) => page.bind(id))
  assert.deepEqual([...ports].sort(), [50000, 50001, 50002])
  assert.equal(page.bind(4), 'EADDRINUSE')
  for (const id of [1, 2, 3]) page.host.close(id)
  await sleep(50)
})

test('what is sent before either socket is open arrives, in order, and also from one that is closed at once', async () => {
  const page = standIn()
  const one = page.bind(1)
  const two = page.bind(2)
  page.send(1, 'first', two)
  page.send(1, 'second', two)
  page.host.close(1)
  await until(() => page.got.length === 2)
  assert.deepEqual(page.got.map(({ socket, text, port }) => [socket, text, port]), [[2, 'first', one], [2, 'second', one]])
  page.host.close(2)
})

test('a port this page has is taken, and free again once its socket is closed', async () => {
  const page = standIn()
  const port = page.bind(1)
  assert.equal(page.bind(2, port), 'EADDRINUSE')
  await sleep(30)
  page.host.close(1)
  await sleep(30)
  assert.equal(page.bind(2, port), port)
  page.host.close(2)
  await sleep(30)
})

test('a port another program holds is changed for another, which the add-on hears of, and the socket works there', async (t) => {
  const other = dgram.createSocket('udp4').bind(0, '127.0.0.1')
  t.after(() => other.close())
  await once(other, 'listening')
  const said = t.mock.method(console, 'warn', () => {})
  const page = standIn()
  const port = other.address().port
  assert.equal(page.bind(1, port), port)
  await until(() => page.moved.length === 1)
  const [[id, now]] = page.moved
  assert.equal(id, 1)
  assert.notEqual(now, port)
  assert.match(said.mock.calls[0].arguments[0], new RegExp(`port ${port} is held by another program, so this socket is on port ${now}`))
  // The add-on hears of the port before the socket is open there, so the first words may find nobody.
  await until(() => { other.send('hello', now, '127.0.0.1'); return page.got.length > 0 })
  assert.equal(page.got[0].text, 'hello')
  page.host.close(1)
})

test('a socket that may not open says so once, and what it is given is dropped', async (t) => {
  const said = t.mock.method(console, 'error', () => {})
  const refusing = { ...later, createSocket: (...args) => { const socket = dgram.createSocket(...args); socket.bind = () => { setTimeout(() => socket.emit('error', Object.assign(new Error('bind EACCES'), { code: 'EACCES' }))); return socket }; return socket } }
  const page = standIn({ sockets: refusing })
  page.bind(1)
  page.send(1, 'lost', 9)
  await sleep(30)
  page.send(1, 'lost too', 9)
  assert.equal(said.mock.calls.length, 1)
  assert.match(said.mock.calls[0].arguments[0], /no socket on port \d+, .*: bind EACCES/)
  page.host.close(1)
  await sleep(30)
})

test('addresses are read in every form that is written', () => {
  assert.deepEqual([...addressBytes('10.2.3.255')], [10, 2, 3, 255])
  assert.deepEqual([...addressBytes('::')], new Array(16).fill(0))
  assert.deepEqual([...addressBytes('fe80::1%eth0')], [0xfe, 0x80, ...new Array(13).fill(0), 1])
  assert.deepEqual([...addressBytes('::ffff:10.2.3.255')], [...new Array(10).fill(0), 255, 255, 10, 2, 3, 255])
  assert.deepEqual([...addressBytes('2001:db8:0:1:2:3:4:5')], [0x20, 1, 0x0d, 0xb8, 0, 0, 0, 1, 0, 2, 0, 3, 0, 4, 0, 5])
})
