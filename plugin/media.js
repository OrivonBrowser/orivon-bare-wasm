// @ts-check
// The programs of this package that hold the add-ons for pictures, sound and video. They are too large to travel in the npm
// package, so each is a file of its release, pinned by its sha256, that a build fetches once for a project that needs it:
// `bare-pictures.tar.gz` has every picture add-on, `bare-media.tar.gz` those and `bare-ffmpeg`. Nothing is fetched in the page:
// the site is given the program as it is given `bare.wasm`.
import { createHash, randomBytes } from 'node:crypto'
import { existsSync, mkdirSync, readdirSync, readFileSync, renameSync, rmSync, statSync, utimesSync, writeFileSync } from 'node:fs'
import { homedir } from 'node:os'
import { dirname, isAbsolute, join, posix } from 'node:path'
import { fileURLToPath } from 'node:url'
import { gunzipSync } from 'node:zlib'
import { maskCode } from './code.js'
import { isFields, problem } from './findings.js'
import { findProgram } from './program.js'
import * as words from './words.js'

/** The folder of this package. */
const OWN = fileURLToPath(new URL('../', import.meta.url))
/** What `bare-media` exports that never loads `bare-ffmpeg`: everything else of it does, or may. */
const STILL = new Set(['image', 'importCodec', 'isCodecSupported', 'detectMimeType', 'supportsQuality', 'decoderAppliesOrientation'])
const FFMPEG = 'bare-ffmpeg'
const MEDIA = 'bare-media'
/** A program that no build used for this long is removed, and so is what an unfinished build left for a day. */
const KEPT = 60 * 24 * 60 * 60 * 1000
const STAGED = 24 * 60 * 60 * 1000

/**
 * The pins, the smaller program first: `media.json` beside the plugin in the published package, the "media" of
 * `packaging/program.json` in this repository.
 */
export function mediaPins (own = OWN) {
  for (const [file, key] of [['plugin/media.json', undefined], ['packaging/program.json', 'media']]) {
    try {
      const read = JSON.parse(readFileSync(join(own, file), 'utf8'))
      const pins = key === undefined ? read : read[key]
      if (Array.isArray(pins)) return pins
    } catch {}
  }
  return []
}

/**
 * Whether the code of `text`, a file that loads `bare-media`, can reach its sound and video. It cannot where every load of it
 * takes the names it uses by name and none of them is more than pictures. Whatever is not read this way counts as it can.
 */
export function soundOrVideo (text) {
  const { code, strings } = maskCode(text)
  const named = (list) => list.split(',').map((one) => one.trim().split(/\s+as\s+|\s*:\s*/)[0]?.trim()).filter(Boolean)
  const safe = []
  const take = (pattern, names) => {
    for (const match of code.matchAll(pattern)) {
      if (strings[Number(match.groups?.from)] === MEDIA && names(match).every((name) => STILL.has(name))) safe.push(match.index + match[0].lastIndexOf(`"${match.groups?.from}"`))
    }
  }
  take(/\b(?:import|export)\s*\{(?<names>[^{}]*)\}\s*from\s*"(?<from>\d+)"/g, (match) => named(match.groups?.names ?? ''))
  take(/\b(?:const|let|var)\s*\{(?<names>[^{}]*)\}\s*=\s*(?:require\s*\(|await\s+import\s*\()\s*"(?<from>\d+)"\s*\)/g, (match) => named(match.groups?.names ?? ''))
  take(/\brequire\s*\(\s*"(?<from>\d+)"\s*\)\s*\.\s*(?<name>[\w$]+)/g, (match) => [match.groups?.name ?? ''])
  return [...code.matchAll(/"(\d+)"/g)].some((match) => strings[Number(match[1])] === MEDIA && !safe.includes(match.index))
}

/**
 * The pin whose program holds what the bundles ask for and the package's own lacks, or undefined. `wanted` are the add-ons no
 * bundle could have; `video` says whether one of them may come to sound or video.
 */
export function pinFor (pins, wanted, video) {
  const media = new Set(pins.flatMap((pin) => pin.addons))
  const asked = [...wanted].filter((one) => media.has(one) && (video || one !== FFMPEG))
  if (asked.length === 0) return undefined
  return pins.find((pin) => asked.every((one) => pin.addons.includes(one)))
}

/** The folder downloads are kept in, of the developer's computer. */
export function cacheFolder (env, platform = process.platform) {
  if (env.ORIVON_BARE_CACHE) return env.ORIVON_BARE_CACHE
  const home = env.HOME || homedir()
  const base = platform === 'win32' ? env.LOCALAPPDATA || join(home, 'AppData/Local') : platform === 'darwin' ? join(home, 'Library/Caches') : (isAbsolute(env.XDG_CACHE_HOME ?? '') ? env.XDG_CACHE_HOME : join(home, '.cache'))
  return join(base, 'orivon-bare-wasm')
}

/** The files of a tar archive as `npm pack` writes one, each under its path with the first folder taken off. */
export function * untar (bytes) {
  const text = (at, length) => bytes.subarray(at, at + length).toString('utf8').split('\0')[0] ?? ''
  let long
  for (let at = 0; at + 512 <= bytes.length;) {
    const name = text(at, 100)
    if (name === '') break
    const prefix = text(at + 345, 155)
    const size = Number.parseInt(text(at + 124, 12).trim(), 8)
    const type = text(at + 156, 1)
    const data = bytes.subarray(at + 512, at + 512 + size)
    at += 512 + Math.ceil(size / 512) * 512
    if (type === 'x') {
      long = /(?:^|\n)\d+ path=([^\n]*)/.exec(data.toString('utf8'))?.[1]
      continue
    }
    const path = (long ?? (prefix === '' ? name : `${prefix}/${name}`)).split('/').slice(1).join('/')
    long = undefined
    if (type !== '0' && type !== '') continue
    if (path === '' || posix.normalize(path).startsWith('..') || path.startsWith('/')) throw new Error(`the archive has a file outside its folder: ${path}`)
    yield { path, data }
  }
}

const sha256 = (bytes) => createHash('sha256').update(bytes).digest('hex')

/** The bytes of the archive: a copy beside the project's package.json, then one beside this package, then the release's. */
async function archiveOf (pin, appDir, own, download) {
  for (const path of [join(appDir, pin.file), join(own, pin.file)]) {
    if (existsSync(path)) return { bytes: readFileSync(path), from: path }
  }
  const answer = await download(pin.url, { signal: AbortSignal.timeout(600_000) })
  if (!answer.ok) throw new Error(`${pin.url} answered ${answer.status}`)
  return { bytes: Buffer.from(await answer.arrayBuffer()), from: pin.url }
}

/**
 * Removes the programs of `cache` that no build used for two months, and what an unfinished fetch left behind. Only names this
 * module made are touched: `ORIVON_BARE_CACHE` may name a folder that holds other things. `keep` is the one in use.
 */
export function prune (cache, keep, now = Date.now()) {
  try {
    for (const name of readdirSync(cache)) {
      const made = /^([0-9a-f]{64})(\.[0-9a-f]{12})?$/.exec(name)
      if (made === null || name === keep) continue
      const path = join(cache, name)
      if (now - statSync(path).mtimeMs > (made[2] === undefined ? KEPT : STAGED)) rmSync(path, { recursive: true, force: true })
    }
  } catch {}
}

/** Marks a kept program as used now. */
const used = (folder) => {
  try {
    const now = new Date()
    utimesSync(folder, now, now)
  } catch {}
}

/**
 * The program of `pin`, as `findProgram` answers one: from the cache folder, into which it is fetched the first time.
 * @param {{ file: string, url: string, sha256: string, addons: string[] }} pin
 */
export async function mediaProgram (pin, { env, appDir, own = OWN, download = fetch }) {
  const folder = join(cacheFolder(env), pin.sha256)
  const wasm = join(folder, 'bare.wasm')
  if (existsSync(folder)) {
    const found = findProgram({}, wasm)
    if (found.program !== undefined) {
      used(folder)
      return found
    }
    rmSync(folder, { recursive: true, force: true })
  }
  const making = `${folder}.${randomBytes(6).toString('hex')}`
  try {
    const { bytes, from } = await archiveOf(pin, appDir, own, download)
    const said = sha256(bytes)
    if (said !== pin.sha256) return { findings: [problem(words.PROJECT_FILE, words.mediaHash(pin.file, from, said, pin.sha256))] }
    for (const { path, data } of untar(gunzipSync(bytes))) {
      mkdirSync(dirname(join(making, path)), { recursive: true })
      writeFileSync(join(making, path), data)
    }
    try {
      renameSync(making, folder)
    } catch (error) {
      // Another build got there first.
      if (!existsSync(wasm)) throw error
    }
  } catch (error) {
    return { findings: [problem(words.PROJECT_FILE, words.mediaUnfetched(pin.file, pin.url, isFields(error?.cause) || error?.cause instanceof Error ? `${error.message}: ${error.cause.message}` : error.message))] }
  } finally {
    rmSync(making, { recursive: true, force: true })
  }
  prune(cacheFolder(env), pin.sha256)
  return findProgram({}, wasm)
}
