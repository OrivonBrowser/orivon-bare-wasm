// The add-ons of a page's own thread out of the npm package, loaded as a page loads them: by the package's own binding.js, over the files a site would
// serve, with sockets that open late. Run it after packaging/pack.mjs:
//
//   PACKAGE=<folder of the package, build/package/package unless it is given> node --experimental-wasm-exnref page/tests/package.test.cjs
'use strict'
const assert = require('node:assert/strict')
const dgram = require('node:dgram')
const { existsSync, readFileSync } = require('node:fs')
const { join, resolve } = require('node:path')
const { test } = require('node:test')

const PACKAGE = resolve(process.env.PACKAGE ?? join(__dirname, '../../build/package/package'))
const PAGE = join(PACKAGE, 'page')
const ADDRESS = '/orivon-plugins/orivon-bare-wasm/'

// What a page has and Node has not: a request that waits, and a browser that opens sockets.
globalThis.XMLHttpRequest = class {
  open (_method, url) { this.file = join(PAGE, url.slice(ADDRESS.length)) }
  overrideMimeType () {}
  send () {
    this.status = existsSync(this.file) ? 200 : 404
    this.responseText = this.status === 200 ? readFileSync(this.file, 'latin1') : ''
  }
}
globalThis.orivon = { net: { udpBind () {} } }
const { Socket } = require('./later-dgram.cjs')
/** The page's sockets, in the order they were made, and what the browser refuses. */
const made = []
let refused = false
dgram.createSocket = (...args) => {
  const socket = new Socket(...args)
  made.push(socket)
  if (refused) socket.bind = () => { setTimeout(() => socket.emit('error', Object.assign(new Error('bind EACCES'), { code: 'EACCES' })), 1); return socket }
  return socket
}
require(join(PACKAGE, 'plugin/runtime/page/load.cjs')).place.ports = [[20000, 29999]]

const sodium = require(join(PAGE, 'sodium-native'))
const UDX = require(join(PAGE, 'udx-native'))
const wait = (ms) => new Promise((resolve) => setTimeout(resolve, ms))

test('sodium-native signs and checks', () => {
  const key = Buffer.alloc(sodium.crypto_sign_PUBLICKEYBYTES)
  const secret = Buffer.alloc(sodium.crypto_sign_SECRETKEYBYTES)
  // The first vector of RFC 8032, section 7.1.
  sodium.crypto_sign_seed_keypair(key, secret, Buffer.from('9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60', 'hex'))
  assert.equal(key.toString('hex'), 'd75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a')
  const signature = Buffer.alloc(sodium.crypto_sign_BYTES)
  sodium.crypto_sign_detached(signature, Buffer.alloc(0), secret)
  assert.equal(signature.toString('hex'), 'e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b')
  assert.equal(sodium.crypto_sign_verify_detached(signature, Buffer.alloc(0), key), true)
  assert.equal(sodium.crypto_sign_verify_detached(signature, Buffer.from('other'), key), false)
})

test('the add-ons that only compute answer, each through its package\'s own module', () => {
  const field = new Uint8Array(4096)
  const quickbit = require(join(PAGE, 'quickbit-native'))
  assert.deepEqual([quickbit.set(field, 30001, true), quickbit.get(field, 30001), quickbit.findFirst(field, true), quickbit.Index.from(field).update(30001)], [true, true, 30001, false])
  const simdle = require(join(PAGE, 'simdle-native'))
  assert.equal(simdle.sum(simdle.cnt(new Uint8Array(16).fill(255))), 128)
  // The check value of CRC-32.
  assert.equal(require(join(PAGE, 'crc-native')).crc32(Buffer.from('123456789')), 0xcbf43926)
  const { Chunker } = require(join(PAGE, 'rabin-native'))
  const chunker = new Chunker({ minSize: 1024, maxSize: 8192 })
  const chunks = [...chunker.push(Buffer.alloc(20000, 7)), chunker.end()]
  assert.deepEqual(chunks.map((one) => one.length), [8192, 8192, 3616])
})

test('an answer that comes later brings nothing else back: a password wiped meanwhile stays wiped', async () => {
  const password = Buffer.from('a secret password')
  const salt = Buffer.alloc(sodium.crypto_pwhash_SALTBYTES, 1)
  const limits = [sodium.crypto_pwhash_OPSLIMIT_MIN, sodium.crypto_pwhash_MEMLIMIT_MIN]
  const now = Buffer.alloc(32)
  sodium.crypto_pwhash(now, password, salt, ...limits, sodium.crypto_pwhash_ALG_DEFAULT)
  const text = Buffer.alloc(sodium.crypto_pwhash_STRBYTES)
  sodium.crypto_pwhash_str(text, password, ...limits)

  const given = Buffer.from(password)
  const later = Buffer.alloc(32)
  const answer = sodium.crypto_pwhash_async(later, given, salt, ...limits, sodium.crypto_pwhash_ALG_DEFAULT)
  given.fill(0)
  await answer
  assert.deepEqual(later, now)
  assert.deepEqual(given, Buffer.alloc(given.length))

  const asked = Buffer.from(password)
  const checked = sodium.crypto_pwhash_str_verify_async(text, asked)
  asked.fill(0)
  assert.equal(await checked, true)
  assert.deepEqual(asked, Buffer.alloc(asked.length))
})

/** Two sockets of one page with a stream between them. */
function pair () {
  const udx = new UDX()
  const sockets = [udx.createSocket(), udx.createSocket()]
  const streams = [udx.createStream(1), udx.createStream(2)]
  for (const socket of sockets) socket.bind(0, '127.0.0.1')
  const [a, b] = streams
  a.connect(sockets[0], 2, sockets[1].address().port, '127.0.0.1')
  b.connect(sockets[1], 1, sockets[0].address().port, '127.0.0.1')
  return { sockets, streams, async end () { for (const stream of streams) stream.destroy(); await Promise.all(sockets.map((socket) => socket.close())) } }
}

test('udx-native carries a stream of a megabyte whole, from sockets that were not open yet', async () => {
  const { streams: [from, to], end } = pair()
  const bytes = Buffer.alloc(1024 * 1024)
  sodium.randombytes_buf(bytes)
  const parts = []
  const got = new Promise((resolve, reject) => { to.on('data', (part) => parts.push(part)); to.on('end', resolve); to.on('error', reject) })
  from.end(bytes)
  await got
  assert.ok(Buffer.concat(parts).equals(bytes))
  to.end()
  await end()
})

test('a datagram to port 0, which any peer may name, throws nothing', async () => {
  const socket = new UDX().createSocket()
  socket.bind(0, '127.0.0.1')
  for (const at of ['before it is open', 'after']) {
    assert.equal(await socket.send(Buffer.from(at), 0, '127.0.0.1'), true)
    socket.trySend(Buffer.from(at), 0, '127.0.0.1')
    await wait(20)
  }
  await socket.close()
})

test('a stream goes on over a socket that the browser ended, and one it will not open again is an error the app can hear', async (t) => {
  const said = t.mock.method(console, 'error', () => {})
  const { sockets: [one], streams: [from, to], end } = pair()
  let got = 0
  to.on('data', (part) => { got += part.length })
  from.write(Buffer.alloc(1000))
  await wait(60)
  assert.equal(got, 1000)

  const { port } = one.address()
  const ours = () => made.filter((socket) => { try { return socket.address().port === port } catch { return false } })
  ours()[0].emit('error', Object.assign(new Error('the datagram port went silent'), { code: 'ETIMEDOUT' }))
  from.write(Buffer.alloc(2000))
  await wait(400)
  assert.equal(got, 3000)
  assert.equal(one.address().port, port)
  assert.equal(said.mock.calls.length, 0)

  const heard = []
  one.on('error', (error) => heard.push(error.code))
  refused = true
  ours()[0].emit('error', Object.assign(new Error('revoked'), { code: 'revoked' }))
  await wait(60)
  refused = false
  assert.deepEqual(heard, ['EACCES'])
  assert.equal(said.mock.calls.length, 1)
  await end()
})

test('the licence texts that the sources ask for are there', () => {
  const text = readFileSync(join(PAGE, 'THIRD-PARTY-NOTICES'), 'utf8')
  for (const [owner, terms] of [['Google Inc.', /Neither the name of Google Inc\. nor the names of/], ['Colin Percival', /Redistribution and use in source and binary forms/], ['Frank Denis', /Permission to use, copy, modify, and/]]) {
    assert.ok(text.includes(owner), owner)
    assert.match(text, terms)
  }
})
