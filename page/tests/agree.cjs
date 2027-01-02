// agree.cjs <folder of suites.sh>: the add-ons that only compute, natively and as a page has them, over the same random input: every answer and every byte they
// leave in a buffer is the same, also where a view starts in the middle of its buffer, its numbers are wide, and the result goes where the input was.
'use strict'
const assert = require('node:assert/strict')
const { createHash } = require('node:crypto')
const { join } = require('node:path')

const both = (name) => {
  const at = join(process.argv[2], name)
  const load = () => { for (const key of Object.keys(require.cache)) if (key.startsWith(at)) delete require.cache[key]; return require(at) }
  delete process.env.PAGE
  const native = load()
  process.env.PAGE = '1'
  return [native, load()]
}

// The same numbers in every run.
let seed = 7
const random = (below) => { seed = (Math.imul(seed, 1103515245) + 12345) >>> 0; return Math.floor(seed / 2 ** 32 * below) }
const bytes = (length, dense = random(3)) => Uint8Array.from({ length }, () => (dense === 0 ? 0 : dense === 1 ? 255 : random(256)))
/** A copy of `data` as `Kind`, from some place inside a buffer of its own: one the native add-ons can read from, which load 16 bytes at a multiple of 16. */
const placed = (data, Kind = Uint8Array) => { const from = 16 * (1 + random(5)); const buffer = new ArrayBuffer(from + data.length + 16); new Uint8Array(buffer, from, data.length).set(data); return new Kind(buffer, from, data.length / Kind.BYTES_PER_ELEMENT) }
/** What `work` answers and leaves in the whole buffers of what it was given, for each of the two. */
function same (pair, inputs, work, what) {
  const [one, other] = pair.map((addon) => {
    const copies = inputs.map((view) => { const buffer = view.buffer.slice(0); return new view.constructor(buffer, view.byteOffset, view.length) })
    const answer = work(addon, ...copies)
    return { answer, left: copies.map((view) => createHash('sha256').update(new Uint8Array(view.buffer)).digest('hex')) }
  })
  assert.deepEqual(other, one, what)
}
const ROUNDS = Number(process.env.ROUNDS ?? 400)
let calls = 0

const quickbit = both('quickbit-native')
for (let i = 0; i < ROUNDS; i++) {
  const field = placed(bytes(16 * (12 + random(300))))
  const n = field.length * 8
  const [bit, value, from, to] = [random(n + 20) - 10, random(2) === 1, random(n), random(n + 1)]
  same(quickbit, [field], (addon, f) => [addon.get(f, bit), addon.set(f, bit, value), addon.get(f, bit), addon.findFirst(f, value, from), addon.findLast(f, value, from)], `quickbit get, set, find ${bit}`)
  same(quickbit, [field], (addon, f) => { addon.fill(f, value, Math.min(from, to), Math.max(from, to)) }, 'quickbit fill')
  const offset = 16 * random(3)
  same(quickbit, [field, placed(bytes(16 * (1 + random(9))))], (addon, f, chunk) => { addon.clear(f, { field: chunk, offset }) }, `quickbit clear at ${offset}`)
  const whole = placed(bytes(4096, 0))
  const second = placed(bytes(4096))
  same(quickbit, [whole, second], (addon, a, b) => {
    const [dense, sparse] = [addon.Index.from(a), addon.Index.from([{ field: a, offset: 0 }, { field: b, offset: 4096 * 3 }])]
    addon.set(a, from % 32768, true)
    return [dense.update(from % 32768), sparse.update(from % 32768), sparse.update(3 * 32768 + to % 32768), ...[0, 1].flatMap((v) => [dense.skipFirst(v, from), dense.skipLast(v, from), sparse.skipFirst(v, from), sparse.skipLast(v, to)])]
  }, 'quickbit index')
  calls += 20
}

const simdle = both('simdle-native')
for (let i = 0; i < ROUNDS; i++) {
  for (const Kind of [Uint8Array, Uint16Array, Uint32Array]) {
    const size = 16 * (1 + random(40))
    const [a, b, result] = [0, 1, 2].map(() => placed(bytes(size), Kind))
    for (const name of ['allo', 'allz', 'sum']) same(simdle, [a], (addon, x) => addon[name](x), `simdle ${name}`)
    for (const name of ['clo', 'clz', 'cnt', 'cto', 'ctz', 'not']) { same(simdle, [a, result], (addon, x, r) => { addon[name](x, r) }, `simdle ${name}`); same(simdle, [a], (addon, x) => { addon[name](x, x) }, `simdle ${name} in place`) }
    for (const name of ['and', 'clear', 'or', 'xor']) { same(simdle, [a, b, result], (addon, x, y, r) => { addon[name](x, y, r) }, `simdle ${name}`); same(simdle, [a, b], (addon, x, y) => { addon[name](x, y, y) }, `simdle ${name} in place`) }
    calls += 23
  }
}

const crc = both('crc-native')
for (let i = 0; i < ROUNDS; i++) { same(crc, [placed(bytes(random(5000), 2))], (addon, x) => addon.crc32(x), 'crc32'); calls++ }

const rabin = both('rabin-native')
for (let i = 0; i < ROUNDS / 20; i++) {
  const options = { minSize: 1024 << random(3), maxSize: 16384 << random(3) }
  const parts = Array.from({ length: 1 + random(4) }, () => placed(bytes(random(90000), 2)))
  same(rabin, parts, (addon, ...given) => {
    const [one, other] = [new addon.Chunker(options), new addon.Chunker(options)]
    // Two at once, each with a handle of its own.
    return [...given.flatMap((part) => [...one.push(part), ...other.push(part.subarray(part.length >> 1))]), one.end(), other.end()]
  }, 'rabin chunks')
  calls += 2
}
console.log(`agree: ${calls} calls answer and write the same`)
