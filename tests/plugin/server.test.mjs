// A server project: `server.run` is the worker, the page gets the module that starts it, and the manifest and files of the
// build are those of a worker.
import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { join } from 'node:path'
import { test } from 'node:test'
import plugin, { LATER_ABOVE } from '../../plugin/index.js'
import * as words from '../../plugin/words.js'
import { appOf, folder } from './support.mjs'
import { program } from './programs.mjs'

const server = (over = {}) => ({ run: 'bin/relay.js', with: 'bare', port: 8174, args: [], env: {}, files: [], ...over })
const FILES = {
  'package.json': '{"name":"app"}',
  'bin/relay.js': "require('../src/index')\n",
  'src/index.js': 'module.exports = 1\n',
  'bin/other.js': "Bare.IPC.write('a program of its own')\n",
  'thread.js': 'Bare.exit()\n'
}
const siteApp = (dir, over = {}) => appOf(dir, { appPath: '/orivon/app', electron: undefined, server: server(), env: program(), ...over })
const dataIn = (app) => JSON.parse(/serverFor\((.*)\)\n$/.exec(readFileSync(join(app.scratch, 'server.mjs'), 'utf8'))[1])

test('server.run is the one worker, nothing is guessed, and the page gets the module that starts it, no replaced import', async () => {
  const app = siteApp(folder(FILES))
  const setup = await plugin.setup(app)
  assert.deepEqual(setup.sources, ['bin/relay.js'])
  assert.equal(setup.imports, undefined)
  assert.equal(setup.deferAddons, undefined)
  assert.deepEqual(Object.keys(setup.servers), ['bare'])
  assert.match(readFileSync(setup.servers.bare, 'utf8'), /serverFor\(null\)/)
  assert.deepEqual(setup.manifest, { crossOriginIsolated: true, capabilities: { fs: {}, net: { concurrentSockets: 512 } } })
  assert.ok(setup.findings.some((one) => one.what === words.programFound('server', 'bin/relay.js', [])))
})

test('"entries" adds workers to it', async () => {
  const setup = await plugin.setup(siteApp(folder(FILES), { options: { entries: ['thread.js', 'bin/relay.js'] } }))
  assert.deepEqual(setup.sources, ['bin/relay.js', 'thread.js'])
})

test('a server.run that is no file of the project is a problem and nothing is built', async () => {
  for (const run of ['bin/none.js', '../x.js']) {
    const setup = await plugin.setup(siteApp(folder(FILES), { server: server({ run }) }))
    assert.deepEqual(setup.findings.map((one) => one.what), [words.programMissing('server', run)])
    assert.deepEqual(await setup.build(), { findings: [] })
  }
})

test('a server something else runs is none of the plugin\'s', async () => {
  assert.deepEqual(await plugin.setup(siteApp(folder(FILES), { server: server({ with: 'node' }) })), {})
})

test('the build gives the server\'s files, no early program, and the data the module starts from', async () => {
  const large = 'x'.repeat(LATER_ABOVE + 1)
  const app = siteApp(folder({ ...FILES, 'web/assets/big.wasm': large, 'web/assets/deep/big2.wasm': large, 'web/assets/small.js': 'ok', 'web/one.bin': large }), { server: server({ files: ['web/assets', 'web/one.bin'] }) })
  const setup = await plugin.setup(app)
  const built = await setup.build()
  assert.deepEqual(Object.keys(built.files).sort(), ['THIRD-PARTY-NOTICES', 'bare.wasm', 'bin/relay.js.bundle'])
  assert.equal(built.early, undefined)
  const data = dataIn(app)
  assert.equal(data.cwd, '/orivon/app')
  assert.deepEqual(data.later, ['/orivon/app/web/assets/big.wasm', '/orivon/app/web/assets/deep/big2.wasm', '/orivon/app/web/one.bin'])
  assert.deepEqual(Object.keys(data.workers), ['bin/relay.js'])
  assert.ok(built.findings.some((one) => one.what.includes('3 files') && one.what.includes('after the server has started')))
})

test('a site that is an Electron app keeps its early program', async () => {
  const app = appOf(folder({ 'package.json': '{}', 'main.js': "require('pear-runtime').run(require.resolve('./w.js'))\n", 'w.js': 'Bare.exit()\n' }), { env: program() })
  const built = await (await plugin.setup(app)).build()
  assert.ok(built.early !== undefined)
  const plain = appOf(app.dir, { env: program(), electron: undefined, appPath: '/orivon/app' })
  assert.equal((await (await plugin.setup(plain)).build()).early, undefined)
})
