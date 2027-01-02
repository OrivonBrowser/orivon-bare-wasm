// A package that names a module for each system in its `imports` or `exports` and none for WASIX: the build goes on with a warning, and the code that uses it throws by name.
import assert from 'node:assert/strict'
import { test } from 'node:test'
import { bundleOf } from '../../plugin/bundle.js'
import { warning } from '../../plugin/findings.js'
import { findProgram } from '../../plugin/program.js'
import * as words from '../../plugin/words.js'
import { program, readBundle } from './programs.mjs'
import { folder } from './support.mjs'

const json = (value) => JSON.stringify(value)
const SYSTEMS = { darwin: './lib/mac.js', linux: './lib/linux.js', win32: './lib/windows.js' }
const clock = (index, more = {}) => ({
  'node_modules/clock/package.json': json({ name: 'clock', version: '1.0.0', main: 'index.js', imports: { '#clock': SYSTEMS, '#tool': { linux: { x64: './tool' } } }, ...more }),
  'node_modules/clock/index.js': index,
  'node_modules/clock/lib/linux.js': "module.exports = 'linux'\n"
})
const WORKER = { 'worker.js': "require('clock')\n" }

async function bundled (files) {
  const made = await bundleOf(folder(files), 'worker.js', findProgram(program()).program)
  if (made.bytes === undefined) return made
  const { resolutions, text } = readBundle(made.bytes)
  return { ...made, resolutions, text }
}
/** Where the import `specifier` of the package's file leads. */
const targetOf = (made, specifier) => { const found = made.resolutions['/node_modules/clock/index.js'][specifier]; return typeof found === 'string' ? found : Object.values(found)[0] }
/** What `module.exports` of a CommonJS text is, or what it throws. */
const run = (text) => { const module = { exports: {} }; new Function('module', 'exports', text)(module, module.exports); return module.exports }
const said = [warning('node_modules/clock/package.json', words.platformMissing('clock', '#clock', ['darwin', 'linux', 'win32']))]

test('the build goes on with one warning, and what was read of the module throws by name when it is used', async () => {
  const made = await bundled({ ...WORKER, ...clock("const Clock = require('#clock')\nmodule.exports = Clock\n") })
  assert.deepEqual(made.findings, said)
  const stand = run(made.text(targetOf(made, '#clock')))
  const wanted = { code: 'ERR_ORIVON_NOT_APPLICABLE', message: /"clock" has "#clock" for darwin, linux, win32 and not for wasix/ }
  assert.throws(() => new stand(), wanted)
  assert.throws(() => stand.now(), { ...wanted, message: /^clock "#clock"\.now: .*not for wasix/ })
  assert.throws(() => `${stand.version}`, wanted)
  assert.throws(() => stand.a.b.c(), wanted)
  assert.throws(() => new (class extends stand.Base {})(), wanted)
  assert.equal(stand.then, undefined)
  assert.equal({} instanceof stand, false)
})

test('a module asked for inside a try throws when it is required, so that what stands behind it is taken', async () => {
  const made = await bundled({ ...WORKER, ...clock("let found\ntry {\n  found = require('#clock')\n} catch {\n  found = null\n}\nmodule.exports = found\n") })
  assert.deepEqual(made.findings, said)
  const target = targetOf(made, '#clock')
  assert.throws(() => run(made.text(target)), { code: 'ERR_ORIVON_NOT_APPLICABLE' })
})

test('names an ES module imports from it are there, each throwing when it is used', async () => {
  const made = await bundled({ ...WORKER, ...clock("import clock, { start, stop as halt } from '#clock'\nexport default [clock, start, halt]\n", { type: 'module' }) })
  assert.deepEqual(made.findings, said)
  const target = targetOf(made, '#clock')
  assert.match(made.text(target), /^module\.exports\.start = /m)
  assert.match(made.text(target), /^module\.exports\.stop = /m)
  assert.throws(() => run(made.text(target)).start(), { code: 'ERR_ORIVON_NOT_APPLICABLE' })
})

test('a file kept for each system is left for Bare to refuse where it is asked for, as on a system there is none for', async () => {
  const made = await bundled({ ...WORKER, ...clock("module.exports = () => require.asset('#tool', __filename)\n") })
  assert.deepEqual(made.findings, [warning('node_modules/clock/package.json', words.platformMissing('clock', '#tool', ['linux']))])
  assert.equal(targetOf(made, '#tool'), '/node_modules/clock/tool.not-for-wasix')
})

test('a package whose exports name systems alone is the same', async () => {
  const made = await bundled({ ...WORKER, ...clock('', { exports: { '.': SYSTEMS } }) })
  assert.deepEqual(made.findings, [warning('node_modules/clock/package.json', words.platformMissing('clock', '.', ['darwin', 'linux', 'win32']))])
})

test('a name nothing defines still stops the build in the project\'s own file, and is a warning in a package', async () => {
  const own = await bundled({ 'package.json': json({ name: 'app', imports: { '#a': './a.js' } }), 'worker.js': "require('#b')\n" })
  assert.deepEqual(own.findings.map((one) => [one.level, one.file]), [['problem', 'worker.js']])
  assert.match(own.findings[0].what, /#b/)
  const deep = await bundled({ ...WORKER, ...clock("try { require('#nothing') } catch {}\n") })
  assert.deepEqual(deep.findings, [warning('node_modules/clock/package.json', words.notDefined('clock', '#nothing'))])
})
