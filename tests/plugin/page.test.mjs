// The add-ons of the page's own thread: which code gets them, what the site holds for them and what it asks.
import assert from 'node:assert/strict'
import { mkdirSync, readFileSync, realpathSync, symlinkSync } from 'node:fs'
import { createRequire } from 'node:module'
import { basename, dirname, join } from 'node:path'
import { test } from 'node:test'
import { createPlugin } from '../../plugin/index.js'
import { PEERS } from '../../plugin/network.js'
import * as words from '../../plugin/words.js'
import { appOf, folder, write } from './support.mjs'

const json = (value) => JSON.stringify(value)
const pkg = (name, version = '1.0.0', dependencies = {}) => ({ [`node_modules/${name}/package.json`]: json({ name, version, dependencies }), [`node_modules/${name}/index.js`]: '' })
const DHT = { ...pkg('hyperdht', '6.0.0', { 'udx-native': '1', 'sodium-universal': '5' }), ...pkg('sodium-universal', '5.0.0', { 'sodium-native': '5' }), ...pkg('udx-native', '1.21.3'), ...pkg('sodium-native', '5.2.2') }
const held = (name, version, main) => ({ [`${name}/package.json`]: json({ name, version }), [`${name}/${main}`]: `module.exports = '${name}'\n`, [`${name}.node.wasm`]: '\0asm' })
const COMPUTE = ['crc-native', 'quickbit-native', 'rabin-native', 'simdle-native']
const PAGE = folder({ ...held('udx-native', '1.22.3', 'lib/udx.js'), ...held('sodium-native', '5.2.2', 'index.js'), ...Object.assign({}, ...COMPUTE.map((name) => held(name, '2.1.0', 'index.js'))), 'THIRD-PARTY-NOTICES': 'whose' })
const plugin = createPlugin({ page: PAGE })
const moduleAt = createRequire(import.meta.url)

async function run (files, over) {
  const dir = folder({ 'package.json': json({ name: 'app' }), ...DHT, ...files })
  const app = appOf(dir, over)
  const setup = await plugin.setup(app)
  return { dir, app, setup, built: await setup.build() }
}

test('a main process that runs HyperDHT gets both add-ons, its UDP and no program, files or isolation', async () => {
  const { setup, built } = await run({ 'main.js': "require('./net')\n", 'net.js': "require('hyperdht')\n" })
  assert.deepEqual(setup.findings.map((one) => one.level), ['hint'])
  assert.match(setup.findings[0].what, /udx-native \(4 bytes\).* as WebAssembly on its own thread, with the JavaScript of the same version: udx-native 1\.21\.3 -> 1\.22\.3$/)
  assert.deepEqual(setup.manifest, { capabilities: { net: { concurrentSockets: 512, udp: PEERS } } })
  assert.deepEqual(setup.deferAddons, [...COMPUTE, 'fs-native-extensions', 'mprotect-native', 'rocksdb-native'])
  assert.equal(setup.imports.hyperswarm, undefined)
  assert.deepEqual(Object.keys(built.files).sort(), ['PAGE-THIRD-PARTY-NOTICES', 'page-clock.js', 'sodium-native.node.wasm', 'udx-native.node.wasm'])
  assert.equal(built.early, undefined)
})

test('the module that stands in for a package says where the site has the add-on, then is the package', async () => {
  const { setup } = await run({ 'main.js': "require('hyperdht')\n", 'orivon.json': json({ capabilities: { net: { udp: { bind: { network: ['5000', '6000-6010'] } } } } }) }, { address: '/orivon-plugins/a-pack/' })
  const require = createRequire(import.meta.url)
  assert.equal(require(setup.imports['udx-native']), 'udx-native')
  assert.equal(basename(setup.imports['udx-native']), 'udx-native.cjs')
  const { place } = require('../../plugin/runtime/page/load.cjs')
  assert.deepEqual(place, { address: '/orivon-plugins/a-pack/', ports: [[5000, 5000], [6000, 6010]] })
})

test('an app whose worker has the sockets keeps them there, and its page still has sodium-native', async () => {
  const { setup } = await run({
    'main.js': "require('pear-runtime').run(require.resolve('./worker.js'))\nrequire('hyperdht')\n",
    'worker.js': "Bare.on('exit', () => {})\nrequire('hyperdht')\n"
  })
  assert.deepEqual(setup.deferAddons, [...COMPUTE, 'udx-native', 'fs-native-extensions', 'mprotect-native', 'rocksdb-native'])
  assert.notEqual(setup.imports.hyperswarm, undefined)
  assert.throws(() => new (moduleAt(setup.imports['udx-native']))(), { message: /^udx-native: .* a page does not have it here\. Keep what uses it in the app's Bare worker/ })
  assert.equal(moduleAt(setup.imports['sodium-native']), 'sodium-native')
  assert.equal(setup.manifest.crossOriginIsolated, true)
})

test('only what the page\'s side loads counts: a file nothing of the app loads, and a package nobody asks for, bring no add-on', async () => {
  const { setup, built } = await run({ 'main.js': '', 'relay.js': "require('hyperdht')\n" })
  assert.deepEqual(setup.findings.map((one) => one.level), ['warning'])
  assert.equal(setup.manifest, undefined)
  assert.equal(built.files, undefined)
})

test('sodium-native alone asks for nothing', async () => {
  const { setup, built } = await run({ 'main.js': "require('sodium-universal')\n" })
  assert.equal(setup.manifest, undefined)
  assert.deepEqual(Object.keys(built.files).sort(), ['PAGE-THIRD-PARTY-NOTICES', 'sodium-native.node.wasm'])
})

test('the page an Electron app opens, and every file of a site that is no Electron app, are the page\'s side', async () => {
  const opened = await run({ 'main.js': '', 'ui/index.html': '<script type="module" src="./app.js"></script>', 'ui/app.js': "import 'hyperdht'\n", 'orivon.json': json({ electron: { main: 'main.js', page: 'ui/index.html' } }) })
  assert.ok(natives(opened.setup).includes('udx-native'))
  const site = await run({ 'src/app.js': "import 'hyperdht'\n" }, { electron: undefined })
  assert.ok(natives(site.setup).includes('udx-native'))
})

test('a plain page with one import of hyperdht and no orivon.json is all a site needs', async () => {
  const { setup, built } = await run({ 'index.html': '<script type="module" src="./app.js"></script>', 'app.js': "import DHT from 'hyperdht'\nnew DHT()\n" }, { electron: undefined })
  assert.deepEqual(setup.findings.map((one) => one.level), ['hint'])
  assert.deepEqual(natives(setup), ['sodium-native', 'udx-native'])
  assert.deepEqual(setup.manifest, { capabilities: { net: { concurrentSockets: 512, udp: PEERS } } })
  assert.deepEqual(Object.keys(built.files).sort(), ['PAGE-THIRD-PARTY-NOTICES', 'page-clock.js', 'sodium-native.node.wasm', 'udx-native.node.wasm'])
})

/** The add-ons the page has, each module of which is the package; the others refuse. */
const natives = (setup) => Object.keys(setup.imports).filter((name) => /-native$/.test(name) && readFileSync(setup.imports[name], 'utf8').startsWith('Object.assign(require(')).sort()
const PLAIN = { electron: undefined }

test('with pnpm, whose packages are links to folders that hold their dependencies beside them, it is the same', async () => {
  const PACKAGES = { hyperswarm: ['4.9.0', ['hyperdht']], hyperdht: ['6.0.0', ['udx-native', 'sodium-universal'], { browser: 'browser.js' }], 'sodium-universal': ['5.0.0', ['sodium-native']], 'udx-native': ['1.22.3', []], 'sodium-native': ['5.2.2', []] }
  const store = (name) => `node_modules/.pnpm/${name}@${PACKAGES[name][0]}/node_modules`
  for (const first of ['hyperdht', 'hyperswarm']) {
    const dir = folder({ 'package.json': json({ name: 'app' }), 'app.js': `import '${first}'\n` })
    const link = (to, at) => { mkdirSync(dirname(join(dir, at)), { recursive: true }); symlinkSync(join(dir, to), join(dir, at)) }
    for (const [name, [version, dependencies, more]] of Object.entries(PACKAGES)) {
      write(dir, { [`${store(name)}/${name}/package.json`]: json({ name, version, ...more, dependencies: Object.fromEntries(dependencies.map((one) => [one, '*'])) }), [`${store(name)}/${name}/index.js`]: '' })
      for (const one of dependencies) link(`${store(one)}/${one}`, `${store(name)}/${one}`)
    }
    link(`${store(first)}/${first}`, `node_modules/${first}`)
    const setup = await plugin.setup(appOf(dir, PLAIN))
    assert.deepEqual(natives(setup), ['sodium-native', 'udx-native'], first)
    assert.equal(setup.imports.hyperdht, join(realpathSync(dir), store('hyperdht'), 'hyperdht/index.js'))
    assert.deepEqual(setup.manifest, { capabilities: { net: { concurrentSockets: 512, udp: PEERS } } })
  }
})

test('what only Node runs beside a page makes the page ask for nothing', async () => {
  const PAGE_FILES = { 'index.html': '<script type="module" src="/app.js"></script>', 'app.js': "import './view.js'\n", 'view.js': '' }
  for (const files of [
    { ...PAGE_FILES, 'seed.mjs': "import 'hyperdht'\n", 'package.json': json({ name: 'app', scripts: { seed: 'node seed.mjs' } }) },
    { ...PAGE_FILES, 'server/index.js': "require('hyperdht')\n" },
    // No page of its own to read, as with a framework: what a script of package.json runs, and all that it loads.
    { 'pages/home.jsx': '', 'seed.mjs': "import './lib/net.mjs'\n", 'lib/net.mjs': "import 'hyperdht'\n", 'package.json': json({ name: 'app', scripts: { seed: 'node seed.mjs' } }) }
  ]) {
    const { setup } = await run(files, PLAIN)
    assert.deepEqual(natives(setup), [])
    assert.equal(setup.manifest, undefined)
  }
})

test('the page\'s side is found through its pages: a script written in one, one it names, a Worker of it, and a framework\'s own files', async () => {
  for (const files of [
    { 'index.html': '<script type="module">\nimport DHT from "hyperdht"\nnew DHT()\n</script>' },
    { 'index.html': '<script type="module">import "./net.js"</script>', 'net.js': "import 'hyperdht'\n" },
    { 'src/index.html': '<script src="./app.js" type=module></script>', 'src/app.js': "new Worker(new URL('./net.js', import.meta.url), { type: 'module' })\n", 'src/net.js': "import 'hyperdht'\n" },
    { 'docs/demo.html': '<script type="module">import "vue"</script>', 'pages/home.jsx': "import 'hyperdht'\n" },
    { 'pages/home.jsx': "import '../lib/net.mjs'\n", 'lib/net.mjs': "import 'hyperdht'\n", 'seed.mjs': "import './lib/net.mjs'\n", 'package.json': json({ name: 'app', scripts: { seed: 'node seed.mjs' } }) }
  ]) assert.deepEqual(natives((await run(files, PLAIN)).setup), ['sodium-native', 'udx-native'], json(Object.keys(files)))
})

test('a list of fewer ports than HyperDHT may open at once is a warning, and says what fails', async () => {
  const listed = async (network) => (await run({ 'main.js': "require('hyperdht')\n", 'orivon.json': json({ capabilities: { net: { udp: { bind: { network } } } } }) })).setup.findings.filter((one) => one.level === 'warning').map((one) => one.what)
  assert.match((await listed(['49737']))[0], /lists 1 port, .*opens two, so it cannot start here \("address already in use"\), and up to 256 more/)
  assert.match((await listed(['5000-5010']))[0], /lists 11 ports, .*opens two, and up to 256 more/)
  assert.deepEqual(await listed(['49152-65535']), [])
})

test('a package that gives a browser another module in place of its own is the one Node gets, where it stands on the sockets', async () => {
  const fields = (name, more) => ({ [`node_modules/${name}/package.json`]: json({ name, version: '1.0.0', ...more }), [`node_modules/${name}/index.js`]: '', [`node_modules/${name}/lib/main.js`]: '' })
  const { dir, setup } = await run({
    'main.js': "require('swarm')\nrequire('other')\n",
    ...fields('swarm', { browser: 'refuses.js', main: 'lib/main', dependencies: { hyperdht: '6' } }),
    ...fields('hyperdht', { browser: 'browser.js', dependencies: { 'udx-native': '1', swarm: '1' } }),
    ...fields('other', { browser: 'browser.js' })
  })
  assert.equal(setup.imports.swarm, join(dir, 'node_modules/swarm/lib/main.js'))
  assert.equal(setup.imports.hyperdht, join(dir, 'node_modules/hyperdht/index.js'))
  assert.equal(setup.imports.other, undefined)
})

test('another major version is a warning with both versions, and the page has no such add-on; an old one that was tried is taken', async () => {
  const { setup, built } = await run({ 'main.js': "require('hyperdht')\n", ...pkg('udx-native', '2.0.0') })
  assert.deepEqual(setup.findings.filter((one) => one.level === 'warning').map((one) => one.what), [words.pageAddonMajor('udx-native', '2.0.0', '1.22.3')])
  assert.deepEqual(natives(setup), ['sodium-native'])
  assert.equal(setup.manifest, undefined)
  assert.deepEqual(Object.keys(built.files).sort(), ['PAGE-THIRD-PARTY-NOTICES', 'sodium-native.node.wasm'])
  const old = await run({ 'main.js': "require('sodium-native')\n", ...pkg('sodium-native', '4.3.3') })
  assert.deepEqual(old.setup.findings.map((one) => one.level), ['hint'])
  assert.deepEqual(natives(old.setup), ['sodium-native'])
})

test('a package that was made without the add-ons answers as before', async () => {
  const bare = createPlugin({ page: join(PAGE, 'nowhere') })
  const dir = folder({ 'package.json': json({ name: 'app' }), ...DHT, 'main.js': "require('hyperdht')\n" })
  const setup = await bare.setup(appOf(dir))
  assert.deepEqual(setup.deferAddons, [...COMPUTE, 'sodium-native', 'udx-native', 'fs-native-extensions', 'mprotect-native', 'rocksdb-native'])
  assert.deepEqual(natives(setup), [])
  assert.deepEqual(setup.findings.map((one) => one.level), ['warning'])
})

test('the add-ons that only compute are in the page too, each where something of the page loads it', async () => {
  const universal = { ...pkg('crc-native', '2.0.0'), 'node_modules/crc-universal/package.json': json({ name: 'crc-universal', version: '1.0.0', browser: { './index.js': './fallback.js' }, optionalDependencies: { 'crc-native': '1' } }), 'node_modules/crc-universal/index.js': "try { module.exports = require('crc-native') } catch { module.exports = 1 }\n" }
  const main = await run({ 'main.js': "require('crc-universal')\nrequire('simdle-native')\n", ...universal, ...pkg('simdle-native', '2.0.0') })
  assert.deepEqual(natives(main.setup), ['crc-native', 'simdle-native'])
  assert.deepEqual(Object.keys(main.built.files).sort(), ['PAGE-THIRD-PARTY-NOTICES', 'crc-native.node.wasm', 'simdle-native.node.wasm'])
  assert.equal(main.setup.manifest, undefined)
  // A bundler gives a plain page the package's own file for browsers, which asks for no add-on.
  const site = await run({ 'index.html': '<script type="module" src="./app.js"></script>', 'app.js': "import 'crc-universal'\n", ...universal }, PLAIN)
  assert.deepEqual(natives(site.setup), [])
})

test('an add-on no page has throws by its own name where it is used, and says where it belongs', async () => {
  const { setup } = await run({ 'main.js': "require('hypercore-storage')\n", ...pkg('hypercore-storage', '3.0.0', { 'rocksdb-native': '3' }), ...pkg('rocksdb-native', '3.0.0') })
  const RocksDB = moduleAt(setup.imports['rocksdb-native'])
  assert.throws(() => new RocksDB('x'), { code: 'ERR_ORIVON_NOT_APPLICABLE', message: /^rocksdb-native: it is a native add-on, and a page does not have it here\. Keep what uses it \(Corestore, and the storage of Hypercore\) in the app's Bare worker, and start that with PearRuntime\.run\(entrypoint, args\)$/ })
  assert.throws(() => moduleAt(setup.imports['fs-native-extensions']).tryLock(3), { message: /^fs-native-extensions\.tryLock: .*Bare worker/ })
})

test('where its user has a way without it, it throws when it is required, so that way is taken', async () => {
  const lock = (text, more = {}) => ({ 'node_modules/locks/package.json': json({ name: 'locks', version: '1.0.0', ...more }), 'node_modules/locks/index.js': text, ...pkg('fs-native-extensions') })
  const atOnce = async (files, main = "require('locks')\n") => { const { setup } = await run({ 'main.js': main, ...files }); return readFileSync(setup.imports['fs-native-extensions'], 'utf8').startsWith('throw ') }
  assert.equal(await atOnce(lock("require('fs-native-extensions')\n", { dependencies: { 'fs-native-extensions': '1' } })), false)
  assert.equal(await atOnce(lock("let f\ntry { f = require('fs-native-extensions') } catch {}\n", { dependencies: { 'fs-native-extensions': '1' } })), true)
  assert.equal(await atOnce(lock('', { optionalDependencies: { 'fs-native-extensions': '1' } })), true)
  assert.equal(await atOnce(pkg('fs-native-extensions'), "try { require('fs-native-extensions') } catch {}\n"), true)
  // One that has no other way would end the page as it loads.
  const both = { ...lock('', { optionalDependencies: { 'fs-native-extensions': '1' } }), 'node_modules/device/package.json': json({ name: 'device', version: '1.0.0', dependencies: { 'fs-native-extensions': '1' } }), 'node_modules/device/index.js': "require('fs-native-extensions')\n" }
  for (const main of ["require('locks')\nrequire('device')\n", "require('device')\nrequire('locks')\n"]) assert.equal(await atOnce(both, main), false)
})

test('a page that makes the package\'s updater is told so when it is built', async () => {
  const files = { 'main.js': "const Pear = require('pear-runtime')\n\nconst pear = new Pear({ dir: '.' })\npear.run(require.resolve('./worker.js'))\n", 'worker.js': "Bare.on('exit', () => {})\nconst Pear = require('pear-runtime')\nnew Pear({})\n" }
  const { setup } = await run(files)
  assert.deepEqual(setup.findings.filter((one) => one.file === 'main.js'), [{ level: 'hint', file: 'main.js', what: words.updaterInPage(3) }])
  assert.match(words.updaterInPage(3), /^makes a new PearRuntime\(\) at line 3, which throws in a page: .*PearRuntime\.run\(entrypoint, args\) starts the worker without one$/)
})

test('what stands on a package the plugin answers itself is not in the page, so it brings no add-on', async () => {
  const STORE = { ...pkg('corestore', '7.1.0', { 'sodium-universal': '5' }), ...pkg('hyperswarm', '4.9.0', { hyperdht: '6' }) }
  const WORKER = { 'worker.js': "Bare.on('exit', () => {})\nrequire('hyperswarm')\n" }
  for (const main of ["require('pear-runtime').run(require.resolve('./worker.js'))\n", "require('pear-runtime').run(require.resolve('./worker.js'))\nrequire('corestore')\nrequire('hyperswarm')\n"]) {
    const { setup, built } = await run({ 'main.js': main, ...WORKER, ...STORE, ...pkg('pear-runtime', '1.4.0', { corestore: '7', hyperswarm: '4' }) })
    assert.deepEqual(natives(setup), [], main)
    assert.deepEqual(Object.keys(built.files ?? {}).filter((file) => file.includes('native')), [])
  }
  // An older Corestore stands on no add-on a page is without, and is the app's own.
  const old = await run({ 'main.js': "require('pear-runtime').run(require.resolve('./worker.js'))\nrequire('corestore')\n", ...WORKER, ...STORE, ...pkg('corestore', '6.18.0', { 'sodium-universal': '5' }) })
  assert.deepEqual(natives(old.setup), ['sodium-native'])
})
