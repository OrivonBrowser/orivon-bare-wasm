// A pack: another package with a program that holds more add-ons, made with `createPlugin`. It goes by its own name, the
// base plugin steps aside where a project lists both, and a warning about an add-on the program lacks names the pack.
import assert from 'node:assert/strict'
import { existsSync, readFileSync, symlinkSync } from 'node:fs'
import { dirname, join } from 'node:path'
import { pathToFileURL } from 'node:url'
import { test } from 'node:test'
import plugin, { createPlugin } from '../../plugin/index.js'
import { PACKS } from '../../plugin/packs.js'
import * as words from '../../plugin/words.js'
import { appOf, folder } from './support.mjs'
import { program } from './programs.mjs'

const json = (value) => JSON.stringify(value)
const PACK = 'orivon-bare-peartube'
const packFiles = (name, manifest = { orivon: { plugin: './plugin.js' }, dependencies: { 'orivon-bare-wasm': '^0.2.0' } }) =>
  ({ [`node_modules/${name}/package.json`]: json({ name, version: '1.0.0', ...manifest }) })
const listing = (names) => json({ name: 'app', devDependencies: Object.fromEntries(names.map((name) => [name, '*'])) })
const ADDON = {
  'node_modules/peartube-ubit-bare/package.json': json({ name: 'peartube-ubit-bare', version: '1.0.0', addon: true }),
  'node_modules/peartube-ubit-bare/index.js': 'module.exports = require.addon()\n'
}
const FILES = { 'main.js': '', 'w.js': "Bare.exit()\nrequire('peartube-ubit-bare')\n", ...ADDON }
const app = (files, over = {}) => appOf(folder({ ...FILES, ...files }), { options: { entries: ['w.js'] }, ...over })

test('a pack is this plugin over its own program, under its own name, in the site and the messages', async () => {
  const env = program(['udx@1.0.0'])
  const own = dirname(env.ORIVON_BARE_PROGRAM)
  for (const given of [own, env.ORIVON_BARE_PROGRAM, pathToFileURL(`${own}/`)]) {
    const pack = createPlugin({ name: PACK, program: given })
    const at = app({ 'package.json': listing([PACK]), ...packFiles(PACK) }, { env: {}, address: `/orivon-plugins/${PACK}/`, options: { entries: ['w.js'], bad: 1 } })
    const bad = await pack.setup(at)
    assert.deepEqual(bad.findings.map((one) => one.what), [words.unknownOption('bad', PACK)])
    at.options = { entries: ['w.js'] }
    const setup = await pack.setup(at)
    const built = await setup.build()
    assert.ok(built.files['bare.wasm'].equals(readFileSync(env.ORIVON_BARE_PROGRAM)))
    assert.ok(built.findings.some((one) => one.what.startsWith(`${PACK}: a WebAssembly worker`)))
    assert.match(readFileSync(setup.imports['bare-sidecar'], 'utf8'), new RegExp(`"name":"${PACK}".*"url":"/orivon-plugins/${PACK}/bare.wasm"`))
  }
})

test('the modules it writes name the runtime by a path from their folder, which holds where this package is not the project\'s own', async () => {
  const setup = await createPlugin({ name: PACK, program: dirname(program().ORIVON_BARE_PROGRAM) }).setup(app({}))
  const text = readFileSync(setup.imports['bare-sidecar'], 'utf8')
  const [, from] = /from "(.*sidecar\.js)"/.exec(text)
  assert.match(from, /^\.\.?\//)
  assert.ok(existsSync(new URL(from, pathToFileURL(setup.imports['bare-sidecar']))), from)
})

test('the base plugin steps aside for a listed pack, with one hint and no problem', async () => {
  for (const name of [PACK, 'somebody-elses-pack']) {
    const at = app({ 'package.json': listing(['orivon-bare-wasm', name]), ...packFiles(name) })
    at.options = {}
    assert.deepEqual(await plugin.setup(at), { findings: [{ level: 'hint', file: 'orivon.json', what: words.stepsAside(name, false) }] })
    at.options = { entries: ['w.js'] }
    assert.deepEqual((await plugin.setup(at)).findings.map((one) => one.what), [words.stepsAside(name, true)])
  }
})

test('a package that is no pack, or one orivon.json leaves out, takes nothing from the base plugin', async () => {
  const other = packFiles('other-plugin', { orivon: { plugin: './x.js' } })
  const library = packFiles('library', { dependencies: { 'orivon-bare-wasm': '1' } })
  const out = { ...packFiles(PACK), 'orivon.json': json({ plugins: { [PACK]: false } }) }
  for (const [names, files] of [[['other-plugin'], other], [['library'], library], [[PACK], out]]) {
    const setup = await plugin.setup(app({ 'package.json': listing(['orivon-bare-wasm', ...names]), ...files }))
    assert.ok(setup.manifest !== undefined, names[0])
  }
})

test('an add-on the program lacks and a known pack holds names the pack to install, and a pack never names itself', async () => {
  const warned = async (name) => {
    const env = program(['udx@1.0.0'])
    const setup = await createPlugin({ name }).setup(app({ 'package.json': listing([name]) }, { env }))
    return (await setup.build()).findings.filter((one) => one.level === 'warning').map((one) => one.what)
  }
  assert.deepEqual(await warned('orivon-bare-wasm'), [words.addonAbsent('peartube-ubit-bare', '1.0.0', ['w.js'], PACK)])
  assert.match((await warned('orivon-bare-wasm'))[0], /npm install --save-dev orivon-bare-peartube/)
  assert.deepEqual(await warned(PACK), [words.addonAbsent('peartube-ubit-bare', '1.0.0', ['w.js'])])
  assert.deepEqual(Object.keys(PACKS), [PACK])
  assert.deepEqual(PACKS[PACK], ['peartube-ubit-bare', 'peartube-soulseek-bare', 'peartube-torrent-bare'])
})

test('a pack follows the links an app\'s install script makes, whether npm left them there, took them out or put a package in their place', async () => {
  const env = program(['udx@1.0.0'])
  const pack = createPlugin({ name: PACK, program: dirname(env.ORIVON_BARE_PROGRAM), links: { events: 'bare-events', os: 'bare-os', dgram: 'bare-dgram' } })
  const bare = (name) => ({ [`node_modules/${name}/package.json`]: json({ name, version: '1.0.0', main: 'index.js' }), [`node_modules/${name}/index.js`]: `module.exports = 'this is ${name}'\n` })
  const files = {
    'package.json': listing([PACK]),
    'w.js': "Bare.exit()\nrequire('events')\nrequire('mdns')\n",
    'node_modules/mdns/package.json': json({ name: 'mdns', version: '1.0.0', main: 'index.js' }),
    'node_modules/mdns/index.js': "require('events')\nrequire('os')\ntry { require('dgram') } catch {}\n",
    ...bare('bare-events'),
    ...bare('bare-os'),
    ...packFiles(PACK)
  }
  const made = async (state, over = {}) => {
    const at = app({ ...files, ...over }, { env: {}, address: `/orivon-plugins/${PACK}/` })
    if (state === 'linked') for (const name of ['events', 'os']) symlinkSync(`bare-${name}`, join(at.dir, 'node_modules', name))
    const setup = await pack.setup(at)
    const built = await setup.build()
    return { text: built.files['w.js.bundle'].toString('utf8'), warned: built.findings.filter((one) => one.level === 'warning').map((one) => one.what) }
  }
  const linked = await made('linked')
  assert.match(linked.text, /this is bare-events/)
  assert.match(linked.text, /this is bare-os/)
  // What the script would link and nobody installed stays a warning.
  assert.deepEqual(linked.warned, [words.packageNeeds('mdns', 'dgram')])
  assert.deepEqual(await made('taken out'), linked)
  assert.deepEqual(await made('replaced', bare('events')), linked)
})
