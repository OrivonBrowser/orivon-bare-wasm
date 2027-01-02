// The plugin's build step: a bundle for each worker, the program listed beside it, what stops it and what is left out.
import assert from 'node:assert/strict'
import { existsSync, readFileSync, writeFileSync } from 'node:fs'
import { dirname, join } from 'node:path'
import { test } from 'node:test'
import { bundleOf } from '../../plugin/bundle.js'
import plugin from '../../plugin/index.js'
import { findProgram } from '../../plugin/program.js'
import * as words from '../../plugin/words.js'
import { hint, problem, warning } from '../../plugin/findings.js'
import { appOf, folder, write } from './support.mjs'
import { program, readBundle, sha256, WASM } from './programs.mjs'

/** The first eight bytes of any WebAssembly module: the smallest valid one. */
const json = (value) => JSON.stringify(value)
const pkg = (name, fields = {}) => json({ name, version: '1.0.0', main: 'index.js', ...fields })

/** A package with a native add-on, as Holepunch's are written. */
const addon = (name, version = '1.0.0', call = 'own', at = `node_modules/${name}`) => ({
  [`${at}/package.json`]: pkg(name, { addon: true, version }),
  [`${at}/index.js`]: `const binding = require('./binding')\nmodule.exports = () => binding.${call}()\n`,
  [`${at}/binding.js`]: 'module.exports = require.addon()\n',
  [`${at}/prebuilds/linux-x64/${name}.bare`]: 'ELF'
})

const FILES = {
  'package.json': pkg('pear-app'),
  'main.js': '',
  'workers/main.js': "Bare.IPC.write('x')\nrequire('swarm')\nrequire('./util')\n",
  'workers/util.js': 'module.exports = 1\n',
  'node_modules/swarm/package.json': pkg('swarm', { dependencies: { udx: '1' } }),
  'node_modules/swarm/index.js': "module.exports = require('udx')\n",
  ...addon('udx')
}
const project = (over = {}) => folder({ ...FILES, ...over })

/** `setup` and `build` of the plugin over a project. */
async function run (dir, env = program(), over = {}) {
  const app = appOf(dir, { env, ...over })
  const setup = await plugin.setup(app)
  const built = await setup.build()
  return { app, setup, built, findings: [...setup.findings, ...built.findings] }
}
const problems = (findings) => findings.filter((one) => one.level === 'problem')
const bundled = (dir, env, entry = 'workers/main.js') => bundleOf(dir, entry, findProgram(env).program)
const dataOf = (app) => JSON.parse(/sidecarFor\((.*)\)\n$/.exec(readFileSync(join(app.scratch, 'bare-sidecar.mjs'), 'utf8'))[1])

test('the site gets the program, one bundle for each worker and the notices, and nothing else', async () => {
  const dir = project()
  const env = program(['udx@1.0.0'], { bare: '1.40.2' })
  const { app, built, findings } = await run(dir, env)
  assert.deepEqual(problems(findings), [])
  assert.deepEqual(Object.keys(built.files).sort(), ['THIRD-PARTY-NOTICES', 'bare.wasm', 'workers/main.js.bundle'])
  assert.deepEqual(built.files['bare.wasm'], readFileSync(env.ORIVON_BARE_PROGRAM))
  const bytes = built.files['workers/main.js.bundle']
  const text = bytes.toString('utf8')
  assert.match(text, /builtin:udx@1\.0\.0/)
  assert.match(text, /\/node_modules\/swarm\/index\.js/)
  for (const never of ['file://', 'ELF', dir]) assert.ok(!text.includes(never), never)

  assert.deepEqual(dataOf(app), {
    program: { url: '/orivon-plugins/orivon-bare-wasm/bare.wasm', sha256: sha256(WASM) },
    cwd: app.appPath,
    bare: '1.40.2',
    workers: { 'workers/main.js': { url: '/orivon-plugins/orivon-bare-wasm/workers/main.js.bundle', sha256: sha256(bytes) } }
  })
  const bundle = `${app.appPath}/workers/main.js.bundle`
  assert.deepEqual(built.early, {
    command: '/orivon-plugins/orivon-bare-wasm/bare.wasm',
    argv0: 'bare',
    args: [bundle],
    env: { HOME: '/orivon/app', TMPDIR: '/orivon/app/tmp', PWD: app.appPath },
    cwd: app.appPath,
    pipes: [3],
    sha256: sha256(WASM),
    files: [{ path: bundle, url: '/orivon-plugins/orivon-bare-wasm/workers/main.js.bundle', sha256: sha256(bytes) }]
  })
})

test('setup answers the packages, the add-ons, the manifest and the workers', async () => {
  const dir = project()
  const app = appOf(dir)
  const setup = await plugin.setup(app)
  const ADDONS = ['crc-native', 'quickbit-native', 'rabin-native', 'simdle-native', 'sodium-native', 'udx-native', 'fs-native-extensions', 'mprotect-native', 'rocksdb-native']
  assert.deepEqual(Object.keys(setup.imports), ['bare-sidecar', 'pear-runtime', 'pear-run', 'corestore', 'hyperswarm', ...ADDONS])
  assert.equal(setup.imports.corestore.since, 7)
  assert.equal(setup.imports.hyperswarm.since, 4)
  assert.ok(Object.values(setup.imports).every((one) => existsSync(typeof one === 'string' ? one : one.file)))
  assert.deepEqual(setup.deferAddons, ADDONS)
  assert.deepEqual(setup.manifest, { crossOriginIsolated: true, capabilities: { fs: {}, net: { concurrentSockets: 512 } } })
  assert.deepEqual(setup.sources, ['workers/main.js'])
  assert.match(readFileSync(setup.imports['bare-sidecar'], 'utf8'), /sidecarFor\(null\)/)
})

test('only a page that runs the bare command gets a module in front of child_process', async () => {
  const withSpawn = project({ 'main.js': "require('child_process').spawn('bare', [require.resolve('./workers/main.js')])\n" })
  const { app, setup } = await run(withSpawn)
  assert.match(readFileSync(setup.wraps.child_process, 'utf8'), /^export \* from 'child_process'\n[\s\S]*spawnFor\(\{"program":/)
  assert.equal(setup.wraps.child_process, join(app.scratch, 'child-process.js'))
  assert.equal((await plugin.setup(appOf(project()))).wraps, undefined)
})

test('the modules of the scratch folder name no path of this machine, and a later setup keeps the data', async () => {
  const dir = project()
  const { app } = await run(dir)
  const read = () => ['bare-sidecar.mjs', 'pear-runtime.mjs', 'pear-run.mjs', 'child-process.js'].map((name) => readFileSync(join(app.scratch, name), 'utf8')).join('')
  const made = read()
  assert.ok(!made.includes(dir))
  await plugin.setup(appOf(dir, { mode: 'check' }))
  assert.equal(read(), made)
})

test('two builds give the same bytes', async () => {
  const dir = project()
  const env = program()
  const [a, b] = [await run(dir, env), await run(dir, env)]
  assert.deepEqual(a.built.files['workers/main.js.bundle'], b.built.files['workers/main.js.bundle'])
})

test('an add-on the program holds in no version is a warning with who asks for it, and the worker is bundled: a package may load it on one system alone', async () => {
  const dir = project()
  const made = await bundled(dir, program(['other@1.0.0']))
  assert.deepEqual(made.findings, [warning('node_modules/udx/package.json', words.addonAbsent('udx', '1.0.0', ['swarm']))])
  assert.match(made.bytes.toString('utf8'), /\/node_modules\/udx\/binding\.js/)
  const helper = project({ 'node_modules/udx/binding.js': "module.exports = require('helper')('.', __filename)\n", 'node_modules/helper/package.json': pkg('helper'), 'node_modules/helper/index.js': 'module.exports = require.addon.bind(require)\n' })
  assert.deepEqual((await bundled(helper, program(['other@1.0.0']))).findings, [warning('node_modules/udx/package.json', words.addonAbsent('udx', '1.0.0', ['swarm']))])
})

/** A program that links udx@1.2.0 and holds its published files in `packages/`. */
const withPackages = (files = addon('udx', '1.2.0', 'append', 'packages/udx')) => program(['udx@1.2.0'], { files: { ...files, 'packages/udx/lib/only-linked.js': '' } })

test('another version of the same major is taken from packages/, saying both versions', async () => {
  const made = await bundled(project(addon('udx', '1.0.0', 'write')), withPackages())
  assert.deepEqual(problems(made.findings), [])
  const text = made.bytes.toString('utf8')
  assert.match(text, /binding\.append\(\)/)
  assert.doesNotMatch(text, /binding\.write\(\)/)
  assert.match(text, /builtin:udx@1\.2\.0/)
  assert.deepEqual(made.replaced, [{ name: 'udx', installed: '1.0.0', linked: '1.2.0' }])
})

test('every package taken from packages/ is one line together, for all the workers of a build', async () => {
  const files = { ...addon('udx', '1.0.0', 'write'), ...addon('rocks', '1.0.0', 'read'), 'workers/main.js': "require('udx')\nrequire('rocks')\n", 'workers/second.js': "require('udx')\n" }
  const dir = folder(files)
  const env = program(['udx@1.2.0', 'rocks@1.1.0'], { files: { ...addon('udx', '1.2.0', 'a', 'packages/udx'), ...addon('rocks', '1.1.0', 'b', 'packages/rocks') } })
  const { built } = await run(dir, env, { options: { entries: ['workers/main.js', 'workers/second.js'] } })
  const lines = built.findings.filter((one) => one.what.includes('packages/'))
  assert.deepEqual(lines, [hint('orivon-plugins/orivon-bare-wasm/', words.addonsReplaced([{ name: 'udx', installed: '1.0.0', linked: '1.2.0' }, { name: 'rocks', installed: '1.0.0', linked: '1.1.0' }]))])
})

test('what the linked version imports comes from the app\'s node_modules', async () => {
  const files = addon('udx', '1.2.0', 'append', 'packages/udx')
  files['packages/udx/index.js'] = "require('./helper')\nrequire('framing')\nrequire('./binding')\n"
  files['packages/udx/helper.js'] = 'module.exports = 1\n'
  const app = { ...addon('udx', '1.0.0', 'write'), 'node_modules/framing/package.json': pkg('framing'), 'node_modules/framing/index.js': "module.exports = 'from the app'\n" }
  const made = await bundled(project(app), withPackages(files))
  assert.deepEqual(problems(made.findings), [])
  assert.match(made.bytes.toString('utf8'), /from the app/)
  assert.match(made.bytes.toString('utf8'), /\/node_modules\/udx\/helper\.js/)
})

test('what the linked version depends on and the app has not installed comes with it, and an installed one stays the app\'s', async () => {
  const files = addon('udx', '1.2.0', 'append', 'packages/udx')
  files['packages/udx/index.js'] = "require('bare-host-parser')\nrequire('./binding')\n"
  files['packages/udx/package.json'] = pkg('udx', { addon: true, version: '1.2.0', dependencies: { 'bare-host-parser': '^1.0.0' } })
  files['packages/bare-host-parser/package.json'] = pkg('bare-host-parser')
  files['packages/bare-host-parser/index.js'] = "module.exports = 'brought along'\n"
  const without = await bundled(project(addon('udx', '1.0.0', 'write')), withPackages(files))
  assert.deepEqual(problems(without.findings), [])
  assert.match(without.bytes.toString('utf8'), /brought along/)
  const app = { ...addon('udx', '1.0.0', 'write'), 'node_modules/bare-host-parser/package.json': pkg('bare-host-parser'), 'node_modules/bare-host-parser/index.js': "module.exports = 'from the app'\n" }
  const own = await bundled(project(app), withPackages(files))
  assert.match(own.bytes.toString('utf8'), /from the app/)
  assert.doesNotMatch(own.bytes.toString('utf8'), /brought along/)
})

test('a linked version outside a dependent\'s range warns, and one inside does not', async () => {
  const asks = (range) => project({ ...addon('udx', '1.0.0', 'write'), 'node_modules/swarm/package.json': pkg('swarm', { dependencies: { udx: range } }) })
  const outside = await bundled(asks('~1.0.0'), withPackages())
  assert.ok(outside.findings.some((one) => one.what === words.addonRange('swarm', 'udx', '~1.0.0', '1.2.0') && one.level === 'warning'))
  const inside = await bundled(asks('^1.0.0'), withPackages())
  assert.deepEqual(inside.findings.filter((one) => one.level === 'warning'), [])
})

test('the linked version itself is taken from packages/ too, where a patch may have taught it, with nothing said; another version without it stops', async () => {
  const same = await bundled(project(addon('udx', '1.2.0', 'own')), withPackages())
  assert.match(same.bytes.toString('utf8'), /binding\.append\(\)/)
  assert.deepEqual(same.replaced, [])
  const alone = await bundled(project(addon('udx', '1.2.0', 'own')), program(['udx@1.2.0']))
  assert.match(alone.bytes.toString('utf8'), /binding\.own\(\)/)
  const without = await bundled(project(addon('udx', '1.0.0', 'write')), program(['udx@1.2.0']))
  assert.deepEqual(problems(without.findings), [problem('node_modules/udx/package.json', words.addonVersion('udx', '1.0.0', ['swarm'], '1.2.0'))])
})

test('a program that starts a daemon runs, and only the start of the daemon refuses, which the build says', async () => {
  const dir = project({
    'workers/main.js': "const daemon = require('bare-daemon')\n",
    'node_modules/bare-daemon/package.json': pkg('bare-daemon', { version: '1.2.5', addon: true }),
    'node_modules/bare-daemon/index.js': "const binding = require('./binding')\nexports.spawn = (file) => binding.spawn(file)\n",
    'node_modules/bare-daemon/binding.js': 'module.exports = require.addon()\n'
  })
  // Held by the program or not: the linked binding cannot start one either, and says only "spawn() failed".
  for (const held of [[], ['bare-daemon@1.2.5']]) {
    const made = await bundled(dir, program(held))
    assert.deepEqual(made.findings, [warning('node_modules/bare-daemon/package.json', words.daemonAbsent('1.2.5', ['workers/main.js']))])
    const module = { exports: {} }
    new Function('module', readBundle(made.bytes).text('/node_modules/bare-daemon/binding.js'))(module)
    assert.throws(() => module.exports.spawn('x'), (error) => error.message.includes(words.NO_DAEMON) && error.code === 'ERR_ORIVON_NOT_APPLICABLE')
  }
})

test('a scoped add-on goes by the name the program registers, scope__name', async () => {
  const dir = project({
    'workers/main.js': "require('@acme/udx')\n",
    'node_modules/@acme/udx/package.json': pkg('@acme/udx', { addon: true }),
    'node_modules/@acme/udx/index.js': 'module.exports = require.addon()\n'
  })
  const made = await bundled(dir, program(['acme__udx@1.0.0']))
  assert.match(made.bytes.toString('utf8'), /builtin:acme__udx@1\.0\.0/)
})

test('a module of the project nobody installed is a problem, one a dependency asks for a warning, and a missing file a problem', async () => {
  const own = await bundled(project({ 'workers/main.js': "require('missing-here')\n" }), program())
  assert.deepEqual(problems(own.findings), [problem('workers/main.js', words.packageMissing('missing-here'))])
  const deeper = await bundled(project({ 'node_modules/swarm/index.js': "try { require('lost') } catch {}\n" }), program())
  assert.deepEqual(problems(deeper.findings), [])
  assert.deepEqual(deeper.findings.filter((one) => one.level === 'warning'), [warning('node_modules/swarm/index.js', words.packageNeeds('swarm', 'lost'))])
  const broken = await bundled(project({ 'workers/main.js': "require('./nowhere')\n" }), program())
  assert.deepEqual(problems(broken.findings), [problem('workers/main.js', words.importMissing('./nowhere'))])
})

test('a guessed worker that cannot be bundled is left out with a warning, a named one stops the build', async () => {
  const dir = project({ 'workers/odd.js': "Bare.exit()\nrequire('missing-here')\n" })
  const guessed = await run(dir)
  assert.deepEqual(problems(guessed.findings), [])
  assert.deepEqual(Object.keys(guessed.built.files).filter((one) => one.endsWith('.bundle')), ['workers/main.js.bundle'])
  assert.ok(guessed.findings.some((one) => one.level === 'warning' && one.file === 'workers/odd.js' && one.what.includes('missing-here') && one.what.includes('"entries"')))
  const named = await run(dir, program(), { options: { entries: ['workers/odd.js', 'workers/main.js'] } })
  assert.deepEqual(problems(named.built.findings), [problem('workers/odd.js', words.packageMissing('missing-here'))])
  assert.equal(named.built.files, undefined)
})

test('a project with no worker gets no files, no manifest and no sources, and the built data says none was found', async () => {
  const dir = folder({ 'main.js': '' })
  const { app, setup, built } = await run(dir)
  assert.deepEqual(setup.findings.map((one) => one.level), ['warning'])
  assert.deepEqual(built, { findings: [] })
  assert.equal(setup.manifest, undefined)
  assert.equal(setup.sources, undefined)
  assert.deepEqual(Object.keys(setup.imports).slice(0, 5), ['bare-sidecar', 'pear-runtime', 'pear-run', 'corestore', 'hyperswarm'])
  assert.deepEqual(dataOf(app), { cwd: app.appPath, workers: {} })
})

test('the program the site gets is the bytes that were hashed, whatever the file holds afterwards', async () => {
  const env = program()
  const { built } = await run(project(), env)
  writeFileSync(env.ORIVON_BARE_PROGRAM, Buffer.concat([WASM, Buffer.from([0, 1, 0])]))
  assert.equal(sha256(built.files['bare.wasm']), built.early.sha256)
})

test('a relative ORIVON_BARE_PROGRAM is read from the working folder', () => {
  const env = program()
  const before = process.cwd()
  process.chdir(dirname(env.ORIVON_BARE_PROGRAM))
  try {
    assert.equal(findProgram({ ORIVON_BARE_PROGRAM: 'bare.wasm' }).program.sha256, sha256(WASM))
  } finally {
    process.chdir(before)
  }
})

test('a problem of the options stops the build', async () => {
  const { built, findings } = await run(project(), program(), { options: { entries: ['none.js'] } })
  assert.deepEqual(problems(findings), [problem('orivon.json', words.entryMissing('none.js'))])
  assert.equal(built.files, undefined)
})

test('packages of the worker that hold Bare\'s network packages are one line with what to write, unless orivon.json says it', async () => {
  const http = { 'node_modules/bare-http1/package.json': pkg('bare-http1'), 'node_modules/bare-http1/index.js': '', 'node_modules/blobs/package.json': pkg('blobs', { imports: { http: { bare: 'bare-http1', default: 'http' } } }), 'node_modules/blobs/index.js': "require('http')\n", 'node_modules/bare-inspector/package.json': pkg('bare-inspector'), 'node_modules/bare-inspector/index.js': "require('bare-http1')\n" }
  const files = { ...http, 'workers/main.js': "Bare.IPC.write('x')\nrequire('blobs')\nrequire('bare-inspector')\n" }
  const said = async (more = {}) => (await run(project({ ...files, ...more }))).findings.filter((one) => one.what.includes('over TCP'))
  assert.deepEqual(await said(), [hint('orivon.json', words.packagesReach(['blobs']))])
  assert.deepEqual(await said({ 'orivon.json': json({ capabilities: { net: { tcp: { connect: ['a.example.com:80'] } } } }) }), [])
  assert.deepEqual(await said({ 'workers/main.js': "Bare.IPC.write('x')\nrequire('bare-inspector')\n" }), [])
})

test('a program without its notices is served with a warning', async () => {
  const env = program()
  const dir = folder({ 'x': '' })
  write(dir, { 'bare.wasm': WASM, 'linked.json': json({ sha256: sha256(WASM), linked: ['udx@1.0.0'] }) })
  const { built, findings } = await run(project(), { ...env, ORIVON_BARE_PROGRAM: join(dir, 'bare.wasm') })
  assert.ok(!('THIRD-PARTY-NOTICES' in built.files))
  assert.ok(findings.some((one) => one.what === words.noNotices))
})

test('the program is refused for another hash, another shape, no module and no file', () => {
  const found = (env) => findProgram(env).findings[0].what
  assert.match(found(program([], { sha: '0'.repeat(64) })), /has the sha256/)
  const dir = folder({ 'bare.wasm': 'not wasm', 'linked.json': json({ sha256: sha256('not wasm'), linked: [] }) })
  assert.equal(found({ ORIVON_BARE_PROGRAM: join(dir, 'bare.wasm') }), words.programNotWasm)
  write(dir, { 'linked.json': json({ linked: ['nothing'] }) })
  assert.equal(found({ ORIVON_BARE_PROGRAM: join(dir, 'bare.wasm') }), words.linkedShape)
  assert.match(found({ ORIVON_BARE_PROGRAM: join(dir, 'none.wasm') }), /cannot be read/)
})

test('with no variable the program is the package\'s own, beside its linked.json', () => {
  const env = program(['c@1.0.0'])
  assert.deepEqual(findProgram({}, env.ORIVON_BARE_PROGRAM).program.linked, ['c@1.0.0'])
})
