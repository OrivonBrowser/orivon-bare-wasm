// A package taken from the program's `packages/` brings what it needs: from `needs/` beside the program, or `packages/` itself, unless the app has a version that fits.
import assert from 'node:assert/strict'
import { test } from 'node:test'
import { bundleOf } from '../../plugin/bundle.js'
import { findProgram } from '../../plugin/program.js'
import * as words from '../../plugin/words.js'
import { program, readBundle } from './programs.mjs'
import { folder } from './support.mjs'

const json = (value) => JSON.stringify(value)
/** A package at `at` whose module says `says` and loads what it depends on. */
const pack = (at, name, version, dependencies = {}, says = `${name} ${version} of ${at.split('/')[0]}`) => ({
  [`${at}/package.json`]: json({ name, version, main: 'index.js', dependencies }),
  [`${at}/index.js`]: `${Object.keys(dependencies).map((one) => `require('${one}')\n`).join('')}module.exports = ${json(says)}\n`
})
const addon = (at, name, version, dependencies) => {
  const files = pack(at, name, version, dependencies)
  return { ...files, [`${at}/package.json`]: json({ name, version, main: 'index.js', addon: true, dependencies }), [`${at}/index.js`]: `require.addon()\n${files[`${at}/index.js`]}` }
}

/** `udx` is linked at 1.2.0, which needs three packages more than 1.0.0 did, one of them linked too. */
const env = () => program(['udx@1.2.0', 'clock@2.1.0'], { files: {
  ...addon('packages/udx', 'udx', '1.2.0', { framing: '^1.1.0', parser: '^1.0.0', clock: '^2.0.0' }),
  ...addon('packages/clock', 'clock', '2.1.0', {}),
  ...pack('needs/framing', 'framing', '1.3.0', { bits: '^1.0.0' }),
  ...pack('needs/parser', 'parser', '1.0.0'),
  ...pack('needs/bits', 'bits', '1.0.4')
} })
const app = (files) => folder({ 'worker.js': "require('udx')\n", ...addon('node_modules/udx', 'udx', '1.0.0', {}), ...files })
const bundled = async (dir) => { const made = await bundleOf(dir, 'worker.js', findProgram(env()).program); return { ...made, text: made.bytes?.toString('utf8') ?? '' } }
/** The files of a bundle. */
const filesOf = ({ bytes }) => Object.keys(readBundle(bytes).files).filter((file) => file.endsWith('index.js')).sort()

test('what a linked package needs and the app lacks comes with it, where npm would have put it', async () => {
  const made = await bundled(app())
  assert.deepEqual(made.findings, [])
  assert.deepEqual(filesOf(made), ['/node_modules/bits/index.js', '/node_modules/clock/index.js', '/node_modules/framing/index.js', '/node_modules/parser/index.js', '/node_modules/udx/index.js'])
  assert.match(made.text, /framing 1\.3\.0 of needs/)
  assert.match(made.text, /builtin:clock@2\.1\.0/)
})

test('a version the app has is taken where it fits, and left to the app alone where it does not', async () => {
  const fits = await bundled(app({ ...pack('node_modules/framing', 'framing', '1.5.0'), ...pack('node_modules/parser', 'parser', '1.0.9') }))
  assert.deepEqual(fits.findings, [])
  assert.match(fits.text, /framing 1\.5\.0 of node_modules/)
  assert.doesNotMatch(fits.text, /of needs/)
  const old = await bundled(app({ 'worker.js': "require('udx')\nrequire('framing')\n", ...pack('node_modules/framing', 'framing', '0.9.0') }))
  assert.deepEqual(old.findings, [])
  assert.ok(filesOf(old).includes('/node_modules/udx/node_modules/framing/index.js'), json(filesOf(old)))
  assert.match(old.text, /framing 0\.9\.0 of node_modules/)
  assert.match(old.text, /framing 1\.3\.0 of needs/)
})

test('an older version that the needed one follows gives way to it everywhere, whatever was read first, so that objects of it pass between packages', async () => {
  for (const worker of ["require('udx')\nrequire('framing')\n", "require('framing')\nrequire('udx')\n"]) {
    const made = await bundled(app({ 'worker.js': worker, ...pack('node_modules/framing', 'framing', '1.0.0') }))
    assert.deepEqual(made.findings, [])
    assert.deepEqual(filesOf(made).filter((file) => file.includes('framing')), ['/node_modules/framing/index.js'])
    assert.match(made.text, /framing 1\.3\.0 of needs/)
    assert.doesNotMatch(made.text, /framing 1\.0\.0/)
  }
})

test('a linked package the app has at another version fits by the version it will get', async () => {
  const made = await bundled(app(addon('node_modules/clock', 'clock', '2.0.0', {})))
  assert.deepEqual(made.findings, [])
  assert.deepEqual(made.replaced.map((one) => `${one.name} ${one.installed} -> ${one.linked}`).sort(), ['clock 2.0.0 -> 2.1.0', 'udx 1.0.0 -> 1.2.0'])
  assert.deepEqual(filesOf(made).filter((file) => file.includes('clock')), ['/node_modules/clock/index.js'])
})

test('the linked version installed by the app itself brings nothing: what it lacks is the app\'s to install', async () => {
  const made = await bundled(app({ ...addon('node_modules/udx', 'udx', '1.2.0', { framing: '^1.1.0', parser: '^1.0.0', clock: '^2.0.0' }) }))
  assert.deepEqual(made.findings.map((one) => one.what).sort(), ['clock', 'framing', 'parser'].map((name) => words.packageNeeds('udx', name)))
})
