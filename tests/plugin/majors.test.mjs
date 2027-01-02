// An add-on the app has in another major version than the program: one that was tried is taken by name (majors.js), and every other one throws by name where it is used.
import assert from 'node:assert/strict'
import { test } from 'node:test'
import { bundleOf } from '../../plugin/bundle.js'
import { warning } from '../../plugin/findings.js'
import { findProgram } from '../../plugin/program.js'
import * as words from '../../plugin/words.js'
import { program, readBundle } from './programs.mjs'
import { folder } from './support.mjs'

const json = (value) => JSON.stringify(value)
const pkg = (name, version, fields = {}) => json({ name, version, main: 'index.js', ...fields })
const addon = (name, version, call, at = `node_modules/${name}`) => ({
  [`${at}/package.json`]: pkg(name, version, { addon: true }),
  [`${at}/index.js`]: `const binding = require('./binding')\nexports.start = () => binding.${call}()\n`,
  [`${at}/binding.js`]: 'module.exports = require.addon()\n'
})
/** A worker that loads `user`, which loads the add-on `name` with the text `index`. */
const app = (name, version, index = `exports.use = require('${name}').start\n`, more = {}) => folder({
  'worker.js': "require('user')\n",
  'node_modules/user/package.json': pkg('user', '1.0.0', { dependencies: { [name]: `^${version}` } }),
  'node_modules/user/index.js': index,
  ...addon(name, version, 'old'),
  ...more
})
const holding = (...linked) => program(linked, { files: Object.assign({}, ...linked.map((one) => { const [name, version] = one.split('@'); return addon(name, version, 'linked', `packages/${name}`) })) })
async function bundled (dir, env) {
  const made = await bundleOf(dir, 'worker.js', findProgram(env).program)
  return { ...made, ...(made.bytes === undefined ? {} : readBundle(made.bytes)) }
}
const run = (text) => { const module = { exports: {} }; new Function('module', 'exports', 'require', text)(module, module.exports, () => ({})); return module.exports }
const refused = (held) => ({ code: 'ERR_ORIVON_NOT_APPLICABLE', message: new RegExp(`^udx\\.old: bare\\.wasm holds ${held} and the app has udx@1\\.0\\.0`) })

test('another major is a warning with who asks for it, and its binding throws by name when it is called', async () => {
  const made = await bundled(app('udx', '1.0.0'), holding('udx@2.1.0'))
  assert.deepEqual(made.findings, [warning('node_modules/udx/package.json', words.addonMajor('udx', '1.0.0', ['user'], ['2.1.0']))])
  assert.match(made.findings[0].what, /holds another major version, 2\.1\.0: the worker runs, .* Install udx@2\.1\.0 where it is used$/)
  assert.doesNotMatch(made.bytes.toString('utf8'), /builtin:udx/)
  assert.throws(() => run(made.text('/node_modules/udx/binding.js')).old(), refused('udx@2\\.1\\.0'))
})

test('one that loads its add-on through a helper is the same', async () => {
  const helper = { 'node_modules/udx/binding.js': "require.addon = require('require-addon')\nmodule.exports = require.addon('.', __filename)\n", 'node_modules/require-addon/package.json': pkg('require-addon', '1.0.0'), 'node_modules/require-addon/index.js': 'module.exports = require.addon\n' }
  const made = await bundled(app('udx', '1.0.0', undefined, helper), holding('udx@2.1.0'))
  assert.deepEqual(made.findings, [warning('node_modules/udx/package.json', words.addonMajor('udx', '1.0.0', ['user'], ['2.1.0']))])
  assert.throws(() => run(made.text('/node_modules/udx/binding.js')).old(), refused('udx@2\\.1\\.0'))
})

test('an old version that says nothing of its add-on and finds it as Node\'s packages do is known by its name', async () => {
  const old = { 'node_modules/udx/package.json': pkg('udx', '1.0.0'), 'node_modules/udx/index.js': "module.exports = require('node-gyp-build')(__dirname)\n", 'node_modules/node-gyp-build/package.json': pkg('node-gyp-build', '4.0.0'), 'node_modules/node-gyp-build/index.js': 'module.exports = (dir) => require.addon(dir)\n' }
  const made = await bundled(app('udx', '1.0.0', undefined, old), holding('udx@2.1.0'))
  assert.deepEqual(made.findings, [warning('node_modules/udx/package.json', words.addonMajor('udx', '1.0.0', ['user'], ['2.1.0']))])
  assert.throws(() => run(made.text('/node_modules/udx/index.js')).old(), refused('udx@2\\.1\\.0'))
})

test('where something on the way to it waits for the failure, Bare refuses it as it is loaded', async () => {
  const near = await bundled(app('udx', '1.0.0', "try {\n  exports.use = require('udx').start\n} catch {\n  exports.use = () => 'another way'\n}\n"), holding('udx@2.1.0'))
  assert.equal(near.text('/node_modules/udx/binding.js'), 'module.exports = require.addon()\n')
  const far = app('udx', '1.0.0', undefined, { 'worker.js': "let user\ntry { user = require('user') } catch {}\n" })
  assert.equal((await bundled(far, holding('udx@2.1.0'))).text('/node_modules/udx/binding.js'), 'module.exports = require.addon()\n')
})

test('an old major whose tests pass over the linked version gets that one\'s JavaScript', async () => {
  const made = await bundled(app('bare-fs', '2.3.5'), holding('bare-fs@4.10.0'))
  assert.deepEqual(made.findings, [])
  assert.deepEqual(made.replaced, [{ name: 'bare-fs', installed: '2.3.5', linked: '4.10.0' }])
  assert.match(made.text('/node_modules/bare-fs/index.js'), /binding\.linked/)
  assert.match(made.bytes.toString('utf8'), /builtin:bare-fs@4\.10\.0/)
})

test('one that keeps its own JavaScript runs over the linked binding it was tried with, and over no other', async () => {
  const made = await bundled(app('bare-tls', '3.2.1'), holding('bare-tls@4.2.2'))
  assert.deepEqual(made.findings, [])
  assert.deepEqual(made.replaced, [])
  assert.match(made.text('/node_modules/bare-tls/index.js'), /binding\.old/)
  assert.match(json(made.resolutions), /builtin:bare-tls@4\.2\.2/)
  assert.doesNotMatch(json([made.resolutions, made.addons]), /builtin:bare-tls@3/)
  const earlier = await bundled(app('bare-tls', '3.1.0'), holding('bare-tls@4.2.2'))
  assert.deepEqual(earlier.findings, [warning('node_modules/bare-tls/package.json', words.addonMajor('bare-tls', '3.1.0', ['user'], ['4.2.2'], ['3.2.1']))])
  assert.match(earlier.findings[0].what, /Install bare-tls@4\.2\.2 or bare-tls@3\.2\.1 where it is used$/)
  const later = await bundled(app('bare-tls', '3.2.1'), holding('bare-tls@4.3.0'))
  assert.deepEqual(later.findings, [warning('node_modules/bare-tls/package.json', words.addonMajor('bare-tls', '3.2.1', ['user'], ['4.3.0']))])
})

test('an old major that an adapter answers gets the adapter where its module is, over the linked version\'s own', async () => {
  for (const version of ['5.0.3', '6.4.0']) {
    const made = await bundled(app('bare-module', version, "exports.use = require('bare-module').createRequire\n"), holding('bare-module@7.5.4'))
    assert.deepEqual(made.findings, [], version)
    assert.deepEqual(made.replaced, [{ name: 'bare-module', installed: version, linked: '7.5.4' }])
    assert.match(made.text('/node_modules/bare-module/index.js'), /require\('\.\/linked-index\.js'\)/)
    assert.match(made.text('/node_modules/bare-module/linked-index.js'), /binding\.linked/)
    assert.match(json(made.resolutions), /builtin:bare-module@7\.5\.4/)
  }
  const seven = await bundled(app('bare-module', '7.5.0'), holding('bare-module@7.5.4'))
  assert.match(seven.text('/node_modules/bare-module/index.js'), /binding\.linked/)
})
