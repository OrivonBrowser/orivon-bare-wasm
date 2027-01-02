// The storage packages in a page's own code: what the site asks for and holds, and the page's locks on its files.
import assert from 'node:assert/strict'
import { createHash } from 'node:crypto'
import { createRequire } from 'node:module'
import { join } from 'node:path'
import { test } from 'node:test'
import { createPlugin } from '../../plugin/index.js'
import { appOf, folder } from './support.mjs'

const require = createRequire(import.meta.url)
const json = (value) => JSON.stringify(value)
const pkg = (name, version = '1.0.0', dependencies = {}) => ({ [`node_modules/${name}/package.json`]: json({ name, version, dependencies }), [`node_modules/${name}/index.js`]: '' })
const held = (name, version) => ({ [`${name}/package.json`]: json({ name, version }), [`${name}/index.js`]: `module.exports = '${name}'\n` })
const PAGE = folder({ ...held('rocksdb-native', '3.21.2'), ...held('fs-native-extensions', '1.6.0'), 'storage.bundle': 'script' })
const WASM = Buffer.from([0, 97, 115, 109, 1, 0, 0, 0])
const PROGRAM = folder({ 'bare.wasm': WASM, 'linked.json': json({ sha256: createHash('sha256').update(WASM).digest('hex'), bare: '1.40.2', linked: [] }), 'THIRD-PARTY-NOTICES': 'whose' })
const plugin = createPlugin({ page: PAGE, program: join(PROGRAM, 'bare.wasm') })
/** The files the shim is found by: its aliases, and the chunk its `fs` takes the table of open files from. */
const SHIM = {
  'node_modules/orivon-shim/package.json': json({ name: 'orivon-shim', version: '0.16.2', exports: { './aliases': './dist/aliases.json' } }),
  'node_modules/orivon-shim/dist/aliases.json': '{}',
  'node_modules/orivon-shim/dist/node/fs.js': 'import {\n  a\n} from "../chunks/chunk-A.js";\n',
  'node_modules/orivon-shim/dist/chunks/chunk-A.js': 'var openFiles = /* @__PURE__ */ new Map();\nvar a = 1;\nexport {\n  openFiles,\n  a\n};\n'
}
const STORE = { ...pkg('corestore', '7.0.0', { 'hypercore-storage': '3' }), ...pkg('hypercore-storage', '3.0.0', { 'rocksdb-native': '3', 'device-file': '2' }), ...pkg('device-file', '2.0.0', { 'fs-native-extensions': '1' }), ...pkg('rocksdb-native', '3.21.0'), ...pkg('fs-native-extensions', '1.6.0'), ...pkg('b4a') }

async function run (files) {
  const dir = folder({ 'package.json': json({ name: 'app' }), ...files })
  const setup = await plugin.setup(appOf(dir))
  return { setup, built: await setup.build() }
}

test('a main process that makes a Corestore gets the storage packages, files, isolation and the program', async () => {
  const { setup, built } = await run({ ...STORE, ...SHIM, 'main.js': "require('corestore')\n" })
  assert.deepEqual(setup.findings.map((one) => one.level), ['hint'])
  assert.match(setup.findings[0].what, /rocksdb-native.* through bare\.wasm/)
  assert.deepEqual(setup.manifest, { crossOriginIsolated: true, capabilities: { fs: {} } })
  assert.deepEqual(Object.keys(setup.imports).filter((name) => ['rocksdb-native', 'fs-native-extensions', 'device-file', 'b4a', 'corestore'].includes(name)).sort(), ['b4a', 'device-file', 'fs-native-extensions', 'rocksdb-native'])
  assert.deepEqual(Object.keys(built.files).sort(), ['THIRD-PARTY-NOTICES', 'bare.wasm', 'page-locks.js', 'storage.bundle'])
})

test('a site with a worker too is told where its shim numbers a file differently from the program', async () => {
  const said = async (files) => (await run(files)).setup.findings.filter((one) => /0\.17\.1/.test(one.what)).length
  const worker = { 'workers/main.js': "Bare.IPC.write('x')\n", 'main.js': "require('corestore')\nrequire('pear-runtime').run(require.resolve('./workers/main.js'))\n" }
  assert.equal(await said({ ...STORE, ...SHIM, ...worker }), 1)
  assert.equal(await said({ ...STORE, ...SHIM, 'node_modules/orivon-shim/package.json': json({ name: 'orivon-shim', version: '0.17.1', exports: { './aliases': './dist/aliases.json' } }), ...worker }), 0)
  assert.equal(await said({ ...STORE, ...SHIM, 'main.js': "require('corestore')\n" }), 0)
})

test('where the shim is not found, the build says so instead of shipping a lock that cannot know its file', async () => {
  const { setup } = await run({ ...STORE, 'main.js': "require('corestore')\n" })
  assert.deepEqual(setup.findings.filter((one) => one.level === 'problem').length, 1)
})

test('an app that loads none of them is given nothing of them', async () => {
  const { setup, built } = await run({ 'main.js': '' })
  assert.equal(setup.manifest, undefined)
  assert.equal(built.files, undefined)
})

const { locksOver, lockName } = require('../../plugin/runtime/page/storage/locks.cjs')

/** Files by descriptor, and Web Locks of which `taken` are another's. */
function made (taken = new Set()) {
  const closers = new Map()
  const dropped = []
  const files = { pathOf: (fd) => (fd < 10 ? '/orivon/app/db/LOCK' : '/orivon/app/other'), onClose: (fd, done) => { closers.set(fd, done) } }
  const holder = { tryNow: (name) => !taken.has(name), take: async () => {}, drop: (name) => { dropped.push(name) }, start () {} }
  return { locks: locksOver(holder, files), closers, dropped }
}

test('the page locks a file as the host names it, one descriptor against another, until the descriptor closes', () => {
  assert.equal(lockName('/orivon/app/db/LOCK'), 'orivon.wasix.lock:db/LOCK')
  const { locks, closers, dropped } = made()
  locks.tryLock(1, 0, 0, true)
  assert.throws(() => locks.tryLock(2, 0, 0, true), { code: 'EAGAIN' })
  closers.get(1)()
  assert.deepEqual(dropped, ['orivon.wasix.lock:db/LOCK'])
  locks.tryLock(2, 0, 0, true)
})

test('readers share and ranges that do not meet are apart, and a file another program holds is refused', () => {
  const { locks } = made()
  locks.tryLock(1, 0, 10, false)
  locks.tryLock(2, 0, 10, false)
  assert.throws(() => locks.tryLock(3, 5, 1, true), { code: 'EAGAIN' })
  locks.tryLock(3, 10, 10, true)
  assert.throws(() => made(new Set(['orivon.wasix.lock:db/LOCK'])).locks.tryLock(1, 0, 0, false), { code: 'EAGAIN' })
})

test('a lock that waits is given when the holder lets go', async () => {
  const { locks } = made()
  locks.tryLock(1, 0, 0, true)
  let given = false
  const waiting = locks.lock(2, 0, 0, true).then(() => { given = true })
  await new Promise((resolve) => setImmediate(resolve))
  assert.equal(given, false)
  locks.unlock(1, 0, 0)
  await waiting
  assert.equal(given, true)
})

const { encode, decoderOf } = require('../../plugin/runtime/page/storage/wire.cjs')

test('a message comes through however the stream cuts it, and its bytes are their own', () => {
  const sent = [1, 'two', null, undefined, true, -5, 2.5, new Uint8Array([9, 8]), [{ a: 3n }], Object.assign(new Error('no'), { code: 'EIO' })]
  const bytes = encode(sent)
  const got = []
  const take = decoderOf((message) => { got.push(message) })
  for (const byte of [...bytes, ...bytes]) take(Buffer.from([byte]))
  assert.equal(got.length, 2)
  assert.deepEqual([...new Uint8Array(got[1][7])], [9, 8])
  assert.equal(got[1][7].byteLength, 2)
  assert.deepEqual(got[0].slice(0, 7), sent.slice(0, 7))
  assert.deepEqual([got[0][8], got[0][9].message, got[0][9].code], [[{ a: 3n }], 'no', 'EIO'])
})
