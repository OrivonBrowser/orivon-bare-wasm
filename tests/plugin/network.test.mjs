// The network permission of a worker that talks to peers: added where its packages stand on UDP sockets, and never beside what
// orivon.json writes about UDP itself.
import assert from 'node:assert/strict'
import { test } from 'node:test'
import plugin from '../../plugin/index.js'
import { PEERS } from '../../plugin/network.js'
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
  assert.deepEqual(await netOf(narrowed), { concurrentSockets: 512, udp: { bind: PEERS.bind } })
  const home = app({ ...files, 'orivon.json': json({ capabilities: { net: { udp: { sendLan: ['32768-65535'] } } } }) })
  assert.deepEqual(await netOf(home), { concurrentSockets: 512, udp: PEERS })
  for (const udp of [{ bind: { local: ['5000'] }, send: [] }, false]) {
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
  assert.deepEqual(await netOf(both), { concurrentSockets: 512, udp: { bind: { network: ['5353', '49152-65535'] }, send: ['*:*'], discovery: true } })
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
