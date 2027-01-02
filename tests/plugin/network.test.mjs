// The network permission of a worker that talks to peers: added where its packages stand on UDP sockets, and never beside what
// orivon.json writes about UDP itself.
import assert from 'node:assert/strict'
import { test } from 'node:test'
import plugin from '../../plugin/index.js'
import { PEERS } from '../../plugin/network.js'
import * as words from '../../plugin/words.js'
import { appOf, folder } from './support.mjs'

const json = (value) => JSON.stringify(value)
const pkg = (name, dependencies = {}) => ({ [`node_modules/${name}/package.json`]: json({ name, version: '1.0.0', dependencies }), [`node_modules/${name}/index.js`]: '' })
const SWARM = { ...pkg('hyperswarm', { hyperdht: '1' }), ...pkg('hyperdht', { 'dht-rpc': '1' }), ...pkg('dht-rpc', { 'udx-native': '1' }), ...pkg('udx-native') }
const app = (files) => folder({ 'package.json': json({ name: 'app' }), 'main.js': "require('pear-runtime').run(require.resolve('./worker.js'))\n", ...SWARM, ...files })
const netOf = async (dir, more) => (await plugin.setup(appOf(dir, more))).manifest?.capabilities.net

test('a worker whose packages stand on UDP sockets asks for them, through a file of the project too', async () => {
  const direct = app({ 'worker.js': "Bare.on('exit', () => {})\nrequire('hyperswarm')\n" })
  assert.deepEqual(await netOf(direct), { concurrentSockets: 512, udp: PEERS })
  const through = app({ 'worker.js': "Bare.on('exit', () => {})\nrequire('./lib/peers')\n", 'lib/peers.js': "require('hyperdht')\n" })
  assert.deepEqual(await netOf(through), { concurrentSockets: 512, udp: PEERS })
})

test('a worker that talks to nobody asks for no network, also where the page\'s side loads Hyperswarm', async () => {
  const dir = app({ 'worker.js': "Bare.on('exit', () => {})\nrequire('store')\n", 'page.js': "require('hyperswarm')\n", ...pkg('store') })
  assert.deepEqual(await netOf(dir), { concurrentSockets: 512 })
})

test('a member of net.udp that orivon.json writes is the developer\'s whole, and the other one is still asked for', async () => {
  const files = { 'worker.js': "Bare.on('exit', () => {})\nrequire('hyperswarm')\n" }
  const narrowed = app({ ...files, 'orivon.json': json({ capabilities: { net: { udp: { send: ['dht.example.com:49737'] } } } }) })
  // Nor is the person's own network asked for by itself, where the developer said where the site may send.
  assert.deepEqual(await netOf(narrowed), { concurrentSockets: 512, udp: { bind: PEERS.bind } })
  // An empty list is how a developer says that the site reaches no device of the person's own network.
  for (const sendLan of [['5683'], []]) {
    const home = app({ ...files, 'orivon.json': json({ capabilities: { net: { udp: { sendLan } } } }) })
    assert.deepEqual(await netOf(home), { concurrentSockets: 512, udp: { bind: PEERS.bind, send: PEERS.send } })
  }
  for (const udp of [{ bind: { local: ['5000'] }, send: [], sendLan: [] }, false]) {
    assert.deepEqual(await netOf(app({ ...files, 'orivon.json': json({ capabilities: { net: { udp } } }) })), { concurrentSockets: 512 })
  }
  const other = app({ ...files, 'orivon.json': json({ capabilities: { net: { tcp: { connect: ['example.com:443'] } } } }) })
  assert.deepEqual(await netOf(other), { concurrentSockets: 512, udp: PEERS })
})

test('a worker that is a file of an installed package asks by what that package lists', async () => {
  const dir = app({ 'node_modules/kit/package.json': json({ name: 'kit', version: '1.0.0', dependencies: { hyperswarm: '1' } }), 'node_modules/kit/worker.js': "require('hyperswarm')\n" })
  assert.deepEqual(await netOf(dir, { options: { entries: ['node_modules/kit/worker.js'] } }), { concurrentSockets: 512, udp: PEERS })
})

test('packages that depend on each other in a circle, and one nobody installed, end the search', async () => {
  const dir = app({ 'worker.js': "Bare.on('exit', () => {})\nrequire('a')\nrequire('lost')\n", ...pkg('a', { b: '1' }), ...pkg('b', { a: '1', lost: '1' }) })
  assert.deepEqual(await netOf(dir), { concurrentSockets: 512 })
})

const MDNS = { ...pkg('bonjour-service', { 'multicast-dns': '7' }), ...pkg('multicast-dns') }

test('a worker that finds its neighbours by multicast-dns also gets its port and discovery', async () => {
  const both = app({ ...MDNS, 'worker.js': "Bare.on('exit', () => {})\nrequire('hyperswarm')\nrequire('bonjour-service')\n" })
  assert.deepEqual(await netOf(both), { concurrentSockets: 512, udp: { bind: { network: ['5353', '49152-65535'] }, send: PEERS.send, sendLan: PEERS.sendLan, discovery: true } })
  const alone = app({ ...MDNS, 'worker.js': "Bare.on('exit', () => {})\nrequire('bonjour-service')\n" })
  assert.deepEqual(await netOf(alone), { concurrentSockets: 512, udp: { bind: { network: ['5353'] }, discovery: true } })
})

test('what orivon.json writes of bind or discovery takes the place of what multicast-dns would ask', async () => {
  const files = { ...MDNS, 'worker.js': "Bare.on('exit', () => {})\nrequire('bonjour-service')\n" }
  const narrowed = app({ ...files, 'orivon.json': json({ capabilities: { net: { udp: { bind: { network: ['49152-65535'] } } } } }) })
  assert.deepEqual(await netOf(narrowed), { concurrentSockets: 512, udp: { discovery: true } })
  const off = app({ ...files, 'orivon.json': json({ capabilities: { net: { udp: { bind: {}, discovery: false } } } }) })
  assert.deepEqual(await netOf(off), { concurrentSockets: 512 })
})

/** What a worker with this text asks of TCP, and what the build says of it. */
async function tcpOf (text, more = {}) {
  const dir = app({ 'worker.js': `Bare.on('exit', () => {})\n${text}`, ...more })
  const setup = await plugin.setup(appOf(dir))
  return { tcp: setup.manifest.capabilities.net.tcp, findings: setup.findings.filter((one) => one.file !== 'orivon.json') }
}

test('an address the worker writes is asked for, each once, and nothing is said of it', async () => {
  const connects = {
    "const fetch = require('bare-fetch')\nfetch('https://api.Example.com/v1?a=1')\nfetch('https://api.example.com/v2', { method: 'POST' })": ['api.example.com:443'],
    "const fetch = require('bare-fetch')\nconst id = 3\nfetch(`https://api.example.com/v1/${id}`)": ['api.example.com:443'],
    "require('bare-fetch/global')\nfetch('http://127.0.0.1:8080')": ['127.0.0.1:8080'],
    "const http = require('bare-http1')\nhttp.get('http://a.example.com/x', f)\nhttp.request({ hostname: 'b.example.com', port: 81, path: '/' })\nhttp.request({ host: 'c.example.com' })": ['a.example.com:80', 'b.example.com:81', 'c.example.com:80'],
    "const https = require('bare-https')\nhttps.request({ host: 'd.example.com', method: 'GET' })": ['d.example.com:443'],
    "const ws = require('bare-ws')\nnew ws.Socket('wss://e.example.com/feed')": ['e.example.com:443'],
    "import { request as ask } from 'bare-https'\nask('https://h.example.com:8443/' + path)": ['h.example.com:8443'],
    "const tcp = require('bare-tcp')\nconst socket = new tcp.Socket()\nsocket.connect(6003, 'i.example.com')\nnew tcp.Socket().connect(6004, 'j.example.com')": ['i.example.com:6003', 'j.example.com:6004'],
    "const net = require('bare-net')\nnet.createConnection(6000, 'f.example.com')\nnet.connect({ port: 6001, host: 'g.example.com' })\nnet.connect(6002)": ['f.example.com:6000', 'g.example.com:6001', 'localhost:6002'],
    "const tls = require('bare-tls')\ntls.connect(853, '::1')": ['[::1]:853']
  }
  for (const [text, connect] of Object.entries(connects)) assert.deepEqual(await tcpOf(text), { tcp: { connect }, findings: [] }, text)
  const listens = {
    "require('bare-http1').createServer(f).listen(8080)": { local: ['8080'] },
    "const server = require('bare-tcp').createServer()\nserver.listen(8081, '127.0.0.1', () => {})": { local: ['8081'] },
    "const server = require('bare-net').createServer()\nserver.listen({ port: 8082, host: 'localhost' })": { local: ['8082'] },
    "const server = require('bare-http1').createServer()\nserver.listen(0, '127.0.0.1')\nserver.listen(8083, '0.0.0.0')\nconst ws = require('bare-ws')\nnew ws.Server({ server })\nnew ws.Server({ port: 8084, host: '::' })": { local: ['49152-65535'], network: ['8083', '8084'] }
  }
  for (const [text, listen] of Object.entries(listens)) assert.deepEqual(await tcpOf(text), { tcp: { listen }, findings: [] }, text)
})

test('an address only the running worker knows is a line with what to write, and is not asked for', async () => {
  const { tcp, findings } = await tcpOf("const fetch = require('bare-fetch')\nmodule.exports = (url) => fetch(url)\n// fetch('https://old.example.com')\nconst note = \"fetch('https://note.example.com')\"\n")
  assert.equal(tcp, undefined)
  assert.deepEqual(findings, [{ level: 'warning', file: 'worker.js', what: words.addressUnread(3, 'connect') }])
  assert.match(findings[0].what, /^line 3 connects to an address that is not written in the code, .*"capabilities": \{ "net": \{ "tcp": \{ "connect": \["example\.com:443"\] \} \} \}/)
  const listening = await tcpOf("const { createServer } = require('bare-http1')\ncreateServer(f).listen(Bare.argv[2])\n")
  assert.deepEqual(listening.findings, [{ level: 'warning', file: 'worker.js', what: words.addressUnread(3, 'listen') }])
  const handed = await tcpOf("const https = require('bare-https')\nstart(https)\n")
  assert.deepEqual(handed.findings, [{ level: 'warning', file: 'worker.js', what: words.addressUnread(3, 'connect') }])
})

test('what orivon.json writes of TCP is the developer\'s answer: nothing is added to it and nothing said', async () => {
  const text = "const fetch = require('bare-fetch')\nfetch(url)\nfetch('https://a.example.com')\nrequire('bare-http1').createServer().listen(port)\n"
  const written = (tcp) => ({ 'orivon.json': json({ capabilities: { net: { tcp } } }) })
  assert.deepEqual(await tcpOf(text, written({ connect: [], listen: {} })), { tcp: undefined, findings: [] })
  const half = await tcpOf(text, written({ connect: ['*:443'] }))
  assert.equal(half.tcp, undefined)
  assert.deepEqual(half.findings.map((one) => one.what), [words.addressUnread(5, 'listen')])
})

test('a file of the worker that opens no connection asks for nothing and is told nothing', async () => {
  assert.deepEqual(await tcpOf("const map = new Map()\nmap.get('https://a.example.com')\nserver.listen(80)\nconst { STATUS_CODES } = require('bare-http1')\n"), { tcp: undefined, findings: [] })
})

test('a file of the project that is no source, as its package.json, does not stand for all the project depends on', async () => {
  const dir = app({ 'package.json': json({ name: 'app', dependencies: { hyperswarm: '4' } }), 'worker.js': "Bare.on('exit', () => {})\nconst { version } = require('./package.json')\n" })
  assert.deepEqual(await netOf(dir), { concurrentSockets: 512 })
})

test('a UDP socket of the worker\'s own is a line with what to write, unless orivon.json writes net.udp', async () => {
  const said = async (text, more) => (await tcpOf(text, more)).findings
  for (const text of ["const dgram = require('bare-dgram')\nconst socket = dgram.createSocket()\nsocket.bind(5000)\n", "const { Socket } = require('bare-dgram')\nnew Socket()\n"]) {
    assert.deepEqual(await said(text), [{ level: 'warning', file: 'worker.js', what: words.udpUnread(3) }], text)
  }
  assert.match(words.udpUnread(3), /^line 3 opens a UDP socket, .*"capabilities": \{ "net": \{ "udp": \{ "bind": \{ "local": \["5000"\] \}, "send": \["example\.com:53"\] \} \} \}/)
  assert.deepEqual(await said("const dgram = require('bare-dgram')\ndgram.createSocket()\n", { 'orivon.json': json({ capabilities: { net: { udp: { send: ['a.example.com:53'] } } } }) }), [])
  assert.deepEqual(await said("const { constants } = require('bare-dgram')\n"), [])
})
