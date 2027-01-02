// Pictures, sound and video: a build gives an app that loads such an add-on the program that has it, fetched once, and leaves
// every other app on the package's own.
import assert from 'node:assert/strict'
import { execFileSync } from 'node:child_process'
import { existsSync, mkdirSync, readFileSync, rmSync, statSync, utimesSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'
import { test } from 'node:test'
import { createPlugin } from '../../plugin/index.js'
import { cacheFolder, mediaProgram, pinFor, soundOrVideo, untar } from '../../plugin/media.js'
import { gunzipSync } from 'node:zlib'
import { appOf, folder } from './support.mjs'
import { program, sha256, WASM } from './programs.mjs'

const json = (value) => JSON.stringify(value)
const addon = (name, version) => ({
  [`${name}/package.json`]: json({ name, version, addon: true, main: 'index.js' }),
  [`${name}/index.js`]: 'module.exports = require.addon()\n',
  [`${name}/LICENSE`]: 'MIT\n'
})
const under = (prefix, files) => Object.fromEntries(Object.entries(files).map(([path, text]) => [`${prefix}/${path}`, text]))

/** A media archive as packaging/media.mjs makes one, and its pin. */
function archive (file, addons) {
  const wasm = Buffer.concat([WASM, Buffer.from(file)])
  const linked = addons.map((one) => `${one}@1.0.0`)
  const staged = folder({ 'package.json': json({ name: 'made', version: '1.0.0' }), 'linked.json': json({ sha256: sha256(wasm), linked }), 'THIRD-PARTY-NOTICES': `notices of ${file}\n`, ...under('packages', Object.assign({}, ...addons.map((one) => addon(one, '1.0.0')))) })
  writeFileSync(join(staged, 'bare.wasm'), wasm)
  const [{ filename }] = Object.values(JSON.parse(execFileSync('npm', ['pack', '--json', '--ignore-scripts'], { cwd: staged, encoding: 'utf8' })))
  const bytes = readFileSync(join(staged, filename))
  return { bytes, wasm, pin: { file, url: `https://example.invalid/${file}`, sha256: sha256(bytes), addons } }
}

const pictures = archive('bare-pictures.tar.gz', ['bare-jpeg'])
const media = archive('bare-media.tar.gz', ['bare-jpeg', 'bare-ffmpeg'])
const PINS = [pictures.pin, media.pin]

const MEDIA_JS = {
  'node_modules/bare-media/package.json': json({ name: 'bare-media', version: '2.13.1', main: 'index.js' }),
  'node_modules/bare-media/index.js': "exports.image = () => import('bare-jpeg')\nexports.video = () => import('bare-ffmpeg')\n",
  ...under('node_modules', { ...addon('bare-jpeg', '1.0.0'), ...addon('bare-ffmpeg', '1.0.0') })
}

async function built (worker, { beside = [pictures, media] } = {}) {
  const dir = folder({ 'main.js': '', 'w.js': `Bare.exit()\n${worker}\n`, ...MEDIA_JS })
  for (const one of beside) writeFileSync(join(dir, one.pin.file), one.bytes)
  const app = appOf(dir, { env: { ...program(['udx@1.0.0']), ORIVON_BARE_CACHE: folder() }, options: { entries: ['w.js'] } })
  const setup = await createPlugin({ media: PINS }).setup(app)
  return await setup.build()
}

test('an app that loads no media add-on keeps bare.wasm', async () => {
  const made = await built('')
  assert.ok(made.files['bare.wasm'])
  assert.equal(made.files['bare-pictures.wasm'], undefined)
})

test('an app that loads a picture add-on gets the pictures program, one with bare-ffmpeg the media one', async () => {
  for (const [worker, file, expected] of [
    ["require('bare-jpeg')", 'bare-pictures.wasm', pictures],
    ["const { image } = require('bare-media')", 'bare-pictures.wasm', pictures],
    ["require('bare-ffmpeg')", 'bare-media.wasm', media],
    ["const { video } = require('bare-media')", 'bare-media.wasm', media],
    ["const all = require('bare-media')", 'bare-media.wasm', media]
  ]) {
    const made = await built(worker)
    assert.ok(made.files[file]?.equals(expected.wasm), `${worker}: ${Object.keys(made.files ?? {}).join()} ${made.findings.map((one) => one.what).join('; ')}`)
    assert.equal(made.files['bare.wasm'], undefined)
    assert.match(made.files['THIRD-PARTY-NOTICES'] === undefined ? '' : readFileSync(made.files['THIRD-PARTY-NOTICES'], 'utf8'), new RegExp(expected.pin.file))
    assert.equal(made.findings.filter((one) => one.level !== 'hint').length, 0, made.findings.map((one) => one.what).join('\n'))
  }
})

test('with no network and no copy, the build stops and says what to do', async () => {
  const made = await built("require('bare-jpeg')", { beside: [] })
  assert.equal(made.files, undefined)
  const [found] = made.findings.filter((one) => one.level === 'problem')
  assert.match(found.what, /could not be fetched/)
  assert.match(found.what, /put bare-pictures\.tar\.gz beside/)
})

test('a program is fetched once, and an archive that is not the pinned one is refused', async () => {
  const env = { ORIVON_BARE_CACHE: folder() }
  let asked = 0
  const download = async () => { asked += 1; return new Response(pictures.bytes) }
  for (let i = 0; i < 2; i += 1) {
    const found = await mediaProgram(pictures.pin, { env, appDir: folder(), own: folder(), download })
    assert.ok(found.program.bytes.equals(pictures.wasm))
  }
  assert.equal(asked, 1)
  const other = await mediaProgram(media.pin, { env, appDir: folder(), own: folder(), download })
  assert.equal(other.program, undefined)
  assert.match(other.findings[0].what, /is not the bare-media\.tar\.gz this release pins/)
})

test('a program no build used for two months leaves the cache, and nothing else does', async () => {
  const cache = folder()
  const old = new Date(Date.now() - 70 * 24 * 60 * 60 * 1000)
  const stale = join(cache, 'a'.repeat(64))
  const staged = join(cache, `${'b'.repeat(64)}.${'0'.repeat(12)}`)
  const recent = join(cache, 'c'.repeat(64))
  const other = join(cache, 'keep-me')
  for (const path of [stale, staged, recent, other]) mkdirSync(path)
  for (const path of [stale, staged, other]) utimesSync(path, old, old)
  const env = { ORIVON_BARE_CACHE: cache }
  await mediaProgram(pictures.pin, { env, appDir: folder(), own: folder(), download: async () => new Response(pictures.bytes) })
  assert.deepEqual([stale, staged, recent, other].map(existsSync), [false, false, true, true])
  // A program used again is not old any more, and a folder left without a program is fetched again.
  const kept = join(cache, pictures.pin.sha256)
  utimesSync(kept, old, old)
  await mediaProgram(pictures.pin, { env, appDir: folder(), own: folder(), download: async () => { throw new Error('no network') } })
  assert.ok(Date.now() - statSync(kept).mtimeMs < 60_000)
  rmSync(join(kept, 'bare.wasm'))
  const again = await mediaProgram(pictures.pin, { env, appDir: folder(), own: folder(), download: async () => new Response(pictures.bytes) })
  assert.ok(again.program.bytes.equals(pictures.wasm))
})

test('the files of an archive are read as npm packed them, long names included', () => {
  const long = `${'a'.repeat(90)}/${'b'.repeat(90)}.js`
  const staged = folder({ 'package.json': json({ name: 'made', version: '1.0.0' }), [long]: 'long\n' })
  const [{ filename }] = Object.values(JSON.parse(execFileSync('npm', ['pack', '--json', '--ignore-scripts'], { cwd: staged, encoding: 'utf8' })))
  const files = new Map([...untar(gunzipSync(readFileSync(join(staged, filename))))].map(({ path, data }) => [path, data.toString()]))
  assert.equal(files.get(long), 'long\n')
  assert.ok(files.has('package.json'))
  assert.ok(existsSync(join(staged, long)))
})

test('only a load that names pictures alone is known to reach no sound or video', () => {
  for (const text of [
    "import { image } from 'bare-media'",
    "import { image as img, detectMimeType } from 'bare-media'",
    "const { image } = require('bare-media')",
    "const { image: img } = await import('bare-media')",
    "require('bare-media').image.decode(x)",
    "// import { video } from 'bare-media'\nimport { image } from 'bare-media'"
  ]) assert.equal(soundOrVideo(text), false, text)
  for (const text of [
    "import { video } from 'bare-media'",
    "import * as media from 'bare-media'",
    "import media from 'bare-media'",
    "const media = require('bare-media')",
    "const { image, ...rest } = require('bare-media')",
    "export * from 'bare-media'",
    "const { importFFmpeg } = require('bare-media')",
    "import { image } from 'bare-media'\nconst all = await import('bare-media')"
  ]) assert.equal(soundOrVideo(text), true, text)
})

test('the choice and the cache folder', () => {
  assert.equal(pinFor(PINS, new Set(['udx-native']), true), undefined)
  assert.equal(pinFor(PINS, new Set(['bare-jpeg']), false), pictures.pin)
  assert.equal(pinFor(PINS, new Set(['bare-jpeg', 'bare-ffmpeg']), false), pictures.pin)
  assert.equal(pinFor(PINS, new Set(['bare-jpeg', 'bare-ffmpeg']), true), media.pin)
  assert.equal(cacheFolder({ HOME: '/h' }, 'linux'), join('/h', '.cache', 'orivon-bare-wasm'))
  assert.equal(cacheFolder({ HOME: '/h' }, 'darwin'), join('/h', 'Library/Caches', 'orivon-bare-wasm'))
  assert.equal(cacheFolder({ LOCALAPPDATA: '/l' }, 'win32'), join('/l', 'orivon-bare-wasm'))
  assert.equal(cacheFolder({ HOME: '/h', XDG_CACHE_HOME: 'rel' }, 'linux'), join('/h', '.cache', 'orivon-bare-wasm'))
})
