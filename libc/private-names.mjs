#!/usr/bin/env node
// private-names.mjs <libc.a>: the library calls its own functions, whatever functions a program has.
//
// On Linux the library never calls a program's function: one that has a read, a close or a rename of its own, with another meaning, works.
// Linked statically by one name for all, the library's fopen would call the program's read. So every function of the archive that another
// part of the library calls, or that shares an object with another, gets a second name, __orivon_libc_<name>, by which the library calls
// it. The first name moves to an object of its own, a function that calls the second, which the linker takes only for a program that
// calls it: one with a variable called link, or a read of other types, has nothing to clash with. For the string, memory, number,
// stream and thread functions, where one call more would be felt, the first name stays beside the second, weak: a program's own comes
// before it, with a warning where the types differ. Done on the objects' tables of symbols, so no source changes.
// malloc and its kind keep one name, as a program that brings its own means the library to use it; so do setjmp and fork, which the
// compiler and the host know by name.
import { execFileSync } from 'node:child_process'
import { readFileSync, renameSync, writeFileSync } from 'node:fs'

const [archive] = process.argv.slice(2)
const PRIVATE = '__orivon_libc_'
const SHARED = new Set(['main', 'wasi_thread_start', 'malloc', 'free', 'calloc', 'realloc', 'reallocarray', 'aligned_alloc', 'memalign', 'posix_memalign', 'valloc', 'pvalloc',
  'malloc_usable_size', 'cfree', 'setjmp', '_setjmp', 'sigsetjmp', 'longjmp', '_longjmp', 'siglongjmp', 'fork', 'vfork'])
const BESIDE = /^(str|mem|wcs|wmem|stp|pthread_|is(?!at)|to(upper|lower))/
const FREQUENT = new Set(`acos asin atan atan2 atof atoi atol atoll btowc ceil clearerr cos cosh exp fabs fclose feof ferror fflush fgetc fgetpos fgets fgetwc fgetws
floor fmod fopen fprintf fputc fputs fputwc fputws fread freopen frexp fscanf fseek fsetpos ftell fwide fwprintf fwrite fwscanf getc getchar
getwc getwchar ldexp log log10 mblen mbrlen mbrtowc mbsinit mbsrtowcs mbstowcs mbtowc modf pow printf putc putchar puts putwc putwchar scanf
setbuf setvbuf sin sinh snprintf sprintf sqrt sscanf swprintf swscanf tan tanh timespec_get ungetc ungetwc vfprintf vfscanf vfwprintf
vfwscanf vprintf vscanf vsnprintf vsprintf vsscanf vswprintf vswscanf vwprintf vwscanf wcrtomb wctob wctomb wctrans wctype wprintf wscanf`.split(/\s+/))
const WEAK = 1, LOCAL = 2, HIDDEN = 4, UNDEFINED = 0x10, EXPLICIT = 0x40, SYMBOLS = 8
const text = new TextDecoder(), bytesOf = (word) => Buffer.from(word)

function leb (value) { const out = []; do { const byte = value & 127; value >>>= 7; out.push(value > 0 ? byte | 128 : byte) } while (value > 0); return Buffer.from(out) }
class Reader {
  constructor (bytes, at = 0) { this.bytes = bytes; this.at = at }
  byte () { return this.bytes[this.at++] }
  number () { let value = 0; for (let shift = 0; ; shift += 7) { const byte = this.byte(); value += (byte & 127) * 2 ** shift; if (byte < 128) return value } }
  name () { const length = this.number(); this.at += length; return text.decode(this.bytes.subarray(this.at - length, this.at)) }
}
const named = (name) => Buffer.concat([leb(Buffer.byteLength(name)), bytesOf(name)])

/** The names of the functions an object imports, by index. */
function imports (body) {
  const reader = new Reader(body); const found = []
  for (let left = reader.number(); left > 0; left--) {
    reader.name(); const field = reader.name(); const kind = reader.byte()
    if (kind === 0) { reader.number(); found.push(field) } else if (kind === 1 || kind === 2) {
      if (kind === 1) reader.byte()
      const flags = reader.number(); reader.number(); if (flags & 1) reader.number()
    } else if (kind === 3) { reader.byte(); reader.byte() } else if (kind === 4) { reader.byte(); reader.number() } else throw new Error(`import of kind ${kind}`)
  }
  return found
}

/** The types of an object's functions, imported ones first, as their bytes, and its `target_features` section. */
function typesOf (bytes) {
  const reader = new Reader(bytes, 8); const types = []; const functions = []; let features = Buffer.alloc(0)
  while (reader.at < bytes.length) {
    const start = reader.at; const id = reader.byte(); const size = reader.number(); const from = reader.at; reader.at = from + size
    const inner = new Reader(bytes, from)
    if (id === 0 && inner.name() === 'target_features') features = bytes.subarray(start, reader.at)
    if (id === 1) {
      for (let left = inner.number(); left > 0; left--) {
        const at = inner.at; if (inner.byte() !== 0x60) throw new Error('a type that is no function')
        const params = inner.number(); inner.at += params; const results = inner.number(); inner.at += results
        types.push({ raw: bytes.subarray(at, inner.at), params })
      }
    }
    if (id === 2) {
      for (let left = inner.number(); left > 0; left--) {
        inner.name(); inner.name(); const kind = inner.byte()
        if (kind === 0) functions.push(inner.number())
        else if (kind === 1 || kind === 2) { if (kind === 1) inner.byte(); const flags = inner.number(); inner.number(); if (flags & 1) inner.number() } else { inner.byte(); inner.byte() }
      }
    }
    if (id === 3) for (let left = inner.number(); left > 0; left--) functions.push(inner.number())
  }
  return { typeOf: (index) => types[functions[index]], features }
}

/** An object with one weak function `name` that calls `to`, of the same type. */
function forwarder (name, to, type, features) {
  const section = (id, ...parts) => { const body = Buffer.concat(parts); return Buffer.concat([Buffer.from([id]), leb(body.length), body]) }
  const gets = Array.from({ length: type.params }, (_, at) => Buffer.concat([Buffer.from([0x20]), leb(at)]))
  const before = Buffer.concat([Buffer.from([0]), ...gets, Buffer.from([0x10])])
  const code = Buffer.concat([before, Buffer.from([0x80, 0x80, 0x80, 0x80, 0, 0x0b])]); const head = Buffer.concat([leb(1), leb(code.length)])
  const symbols = Buffer.concat([leb(2), Buffer.from([0]), leb(WEAK), leb(1), named(name), Buffer.from([0]), leb(UNDEFINED | EXPLICIT), leb(0), named(to)])
  return Buffer.concat([bytesOf('\0asm'), Buffer.from([1, 0, 0, 0]), section(1, leb(1), type.raw), section(2, leb(1), named('env'), named(to), Buffer.from([0, 0])),
    section(3, Buffer.from([1, 0])), section(10, head, code), section(0, named('linking'), leb(2), Buffer.from([SYMBOLS]), leb(symbols.length), symbols),
    // R_WASM_FUNCTION_INDEX_LEB of symbol 1, in the fourth section.
    section(0, named('reloc.CODE'), leb(3), leb(1), Buffer.from([0]), leb(head.length + before.length), leb(1)), features])
}

/** An object in pieces: `symbols` is what its table holds, `write(symbols)` the object with another table. */
function object (bytes) {
  if (bytes.length < 8 || bytes.readUInt32LE(0) !== 0x6d736100) return undefined
  const reader = new Reader(bytes, 8); let functions = []; let table
  while (reader.at < bytes.length) {
    const start = reader.at; const id = reader.byte(); const size = reader.number(); const from = reader.at
    reader.at = from + size
    if (id === 2) functions = imports(bytes.subarray(from, from + size))
    if (id !== 0) continue
    const inner = new Reader(bytes, from); if (inner.name() !== 'linking') continue
    const version = inner.number(); const parts = []
    while (inner.at < from + size) { const kind = inner.byte(); const length = inner.number(); parts.push({ kind, body: bytes.subarray(inner.at, inner.at + length) }); inner.at += length }
    table = { start, end: from + size, version, parts }
  }
  const part = table?.parts.find((one) => one.kind === SYMBOLS); if (part === undefined) return undefined
  const list = new Reader(part.body); const symbols = []
  for (let left = list.number(); left > 0; left--) {
    const at = list.at; const kind = list.byte(); const flags = list.number(); const one = { kind, flags }
    if (kind === 1) { list.name(); if (!(flags & UNDEFINED)) { list.number(); list.number(); list.number() } } else if (kind === 3) list.number()
    else { one.index = list.number(); if (!(flags & UNDEFINED) || flags & EXPLICIT) one.name = list.name(); else if (kind === 0) one.name = functions[one.index] }
    one.raw = part.body.subarray(at, list.at); symbols.push(one)
  }
  const write = (changed) => {
    const body = Buffer.concat([leb(changed.length), ...changed.map((one) => one.raw ?? Buffer.concat([Buffer.from([0]), leb(one.flags), leb(one.index), named(one.name)]))])
    const parts = table.parts.map((one) => one === part ? { kind: SYMBOLS, body } : one)
    const linking = Buffer.concat([named('linking'), leb(table.version), ...parts.flatMap((one) => [Buffer.from([one.kind]), leb(one.body.length), one.body])])
    return Buffer.concat([bytes.subarray(0, table.start), Buffer.from([0]), leb(linking.length), linking, bytes.subarray(table.end)])
  }
  return { symbols, write }
}

const whole = readFileSync(archive); const members = []
if (text.decode(whole.subarray(0, 8)) !== '!<arch>\n') throw new Error(`${archive} is no archive`)
for (let at = 8; at < whole.length;) {
  const head = whole.subarray(at, at + 60); const size = Number(text.decode(head.subarray(48, 58)))
  members.push({ head, body: whole.subarray(at + 60, at + 60 + size), parsed: undefined }); at += 60 + size + (size & 1)
}
const kept = members.filter(({ head }) => !/^\/(SYM64\/)? /.test(text.decode(head.subarray(0, 16))))
const defined = new Map(); const called = new Set()
for (const member of kept) {
  member.parsed = object(member.body)
  for (const { kind, flags, name } of member.parsed?.symbols ?? []) {
    if (name?.startsWith(PRIVATE)) { console.log('private-names: done before'); process.exit(0) }
    if (kind !== 0 || flags & LOCAL) continue
    if (flags & UNDEFINED) called.add(name); else defined.set(name, (defined.get(name) ?? 0) + 1)
  }
}
// A function nobody else calls can clash too where its object holds another one, for which the linker takes it.
const beside = kept.flatMap(({ parsed }) => {
  const names = (parsed?.symbols ?? []).filter(({ flags }) => !(flags & (LOCAL | UNDEFINED)))
  return names.length > 1 ? names.filter(({ kind }) => kind === 0).map(({ name }) => name) : []
})
const own = new Set([...called, ...beside].filter((name) => defined.has(name) && !name.startsWith('_') && !SHARED.has(name)))
const forwarders = []
for (const member of kept) {
  if (member.parsed === undefined) continue
  const more = []; let types; let changed = false
  const symbols = member.parsed.symbols.map((one) => {
    if (one.kind !== 0 || one.flags & LOCAL || !own.has(one.name)) return one
    changed = true
    const name = PRIVATE + one.name
    if (one.flags & UNDEFINED) return { flags: one.flags | EXPLICIT, index: one.index, name }
    // What the object itself calls goes by this entry, so the private name takes its place and the program's is added.
    if (FREQUENT.has(one.name) || BESIDE.test(one.name) || defined.get(one.name) > 1) more.push({ flags: one.flags | WEAK, index: one.index, name: one.name })
    else {
      types ??= typesOf(member.body)
      const head = Buffer.from(member.head); head.write(`own${forwarders.length}.o/`.padEnd(16), 0, 'latin1')
      forwarders.push({ head, body: forwarder(one.name, name, types.typeOf(one.index), types.features) })
    }
    return { flags: one.flags | HIDDEN, index: one.index, name }
  })
  if (changed) member.body = member.parsed.write([...symbols, ...more])
}
const out = [bytesOf('!<arch>\n')]
for (const { head, body } of [...kept, ...forwarders]) {
  const sized = Buffer.from(head); sized.write(String(body.length).padEnd(10), 48, 'latin1'); out.push(sized, body)
  if (body.length & 1) out.push(bytesOf('\n'))
}
writeFileSync(`${archive}.new`, Buffer.concat(out)); renameSync(`${archive}.new`, archive)
execFileSync(process.env.LLVM_RANLIB ?? 'llvm-ranlib', [archive], { stdio: 'inherit' })
console.log(`private-names: ${own.size} functions have a name of the library's own, ${forwarders.length} of them in two objects`)
