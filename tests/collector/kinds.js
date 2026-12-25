// Whatever can be part of a cycle leaves with it. Each kind makes an object that refers to `held`, and `held` refers back to it.
const Realm = require('bare-realm')
const EventEmitter = require('bare-events')
const AsyncContext = globalThis.AsyncContext

const never = new Promise(() => {})
const kinds = {
  'an object': (held) => ({ held }),
  'an array': (held) => [held],
  'a function': (held) => () => held,
  'a bound function': (held) => function () {}.bind(held),
  'an accessor': (held) => ({ get x () { return held } }),
  'a class': (held) => class { static held = held },
  'a private field': (held) => new (class { #held = held; get () { return this.#held } })(),
  'arguments': (held) => (function () { return arguments })(held),
  'mapped arguments': (held) => (function (a) { return [arguments, () => { a = held }] })(held),
  'a Map': (held) => new Map([[held, held]]),
  'a Set': (held) => new Set([held]),
  'a Map iterator': (held) => { const it = new Map([[1, held]]).entries(); it.next(); return it },
  'a WeakMap value': (held) => { const map = new WeakMap(); map.set(held, { held, map }); return map },
  'a WeakRef': (held) => { const ref = new WeakRef(held); ref.held = held; return ref },
  'a Proxy': (held) => new Proxy({}, { held }),
  'a typed array': (held) => Object.assign(new Uint8Array(8), { held }),
  'a DataView': (held) => Object.assign(new DataView(new ArrayBuffer(8)), { held }),
  'a Buffer': (held) => Object.assign(Buffer.alloc(8), { held }),
  'a promise': (held) => Object.assign(new Promise(() => {}), { held }),
  'a promise fulfilled with it': (held) => Promise.resolve([held]),
  'a promise reaction': (held) => { const p = new Promise(() => {}); p.then(() => held); return p },
  'a resolving function': (held) => { let f; const p = new Promise((resolve) => { f = resolve }); p.held = held; return f },
  'a generator': (held) => { const g = (function * () { yield held; yield held })(); g.next(); return g },
  'an async function that waits': (held) => { const wait = { held }; const p = new Promise((resolve) => { wait.resolve = resolve }); (async () => { await p; return held })(); wait.p = p; return wait },
  'an async generator': (held) => { const g = (async function * () { yield held })(); g.held = held; return g },
  'an async generator that waits': (held) => { const p = new Promise(() => {}); const g = (async function * () { await p; yield held })(); g.next(); g.p = p; return g },
  'an iterator helper': (held) => [held].values().map(() => held),
  'an error': (held) => new Error('x', { cause: held }),
  'an error whose stack is prepared': (held) => {
    Error.prepareStackTrace = (error, sites) => ({ error, sites, held })
    try { const error = new Error('x'); error.held = held; void error.stack; return error } finally { delete Error.prepareStackTrace }
  },
  'an error whose stack is still to be prepared': (held) => {
    Error.prepareStackTrace = () => held
    try { return Object.assign(new Error('x'), { held }) } finally { delete Error.prepareStackTrace }
  },
  'a regular expression': (held) => Object.assign(/x/g, { held }),
  'a template': (held) => { const tag = (strings) => strings; return { held, strings: tag`a${1}b` } },
  'a DisposableStack': (held) => { if (typeof DisposableStack === 'undefined') return { held }; const s = new DisposableStack(); s.defer(() => held); return s },
  'a finalization registry': (held) => { const r = new FinalizationRegistry(() => held); r.register(held, 1); return r },
  'a function made by the engine': (held) => new Function('held', 'return () => held')(held),
  'an Intl object': (held) => Object.assign(new Intl.NumberFormat('en'), { held }),
  'an Intl function': (held) => { const f = new Intl.Collator('en'); f.compare.held = held; return f },
  'a date': (held) => Object.assign(new Date(0), { held }),
  'an emitter': (held) => { const e = new EventEmitter(); e.on('x', () => held); return e },
  'a timer that is cleared': (held) => { const t = setTimeout(() => held, 1e9); clearTimeout(t); t.held = held; return t },
  'a timer that fired': (held) => { const t = setTimeout(() => held, 0); t.held = held; return t },
  'an immediate': (held) => { const t = setImmediate(() => held); t.held = held; return t },
  'an abort signal': (held) => { const { AbortController } = require('bare-abort-controller'); const c = new AbortController(); c.signal.addEventListener?.('abort', () => held); c.held = held; return c },
  'a realm': (held) => { const realm = new Realm(); realm.evaluate('(held) => { globalThis.held = held }')(held); return realm.evaluate('globalThis') },
  'a function of a realm': (held) => new Realm().evaluate('(held) => () => held')(held),
  'a URL': (held) => Object.assign(new (require('bare-url').URL)('http://a.b/c'), { held })
}
if (AsyncContext) kinds['an async context'] = (held) => { const v = new AsyncContext.Variable(); return v.run(held, () => new AsyncContext.Snapshot()) }

const EACH = 20
const count = {}
const registry = globalThis.registry = new FinalizationRegistry((name) => { count[name]++ })
for (const [name, make] of Object.entries(kinds)) {
  count[name] = 0
  for (let i = 0; i < EACH; i++) {
    const held = { name }
    held.back = make(held)
    registry.register(held, name)
  }
}

let turns = 0
setTimeout(function turn () {
  for (let i = 0; i < 300000; i++) { const a = {}; a.a = a } // for the collector to have a reason
  if (++turns < 6) return setTimeout(turn, 1)
  let bad = 0
  for (const name in kinds) {
    if (count[name] >= EACH - 1) continue
    bad++
    console.log('WRONG', `${name}: ${count[name]} of ${EACH}`)
  }
  console.log(bad ? 'WRONG' : 'ok', `${Object.keys(kinds).length - bad} of ${Object.keys(kinds).length} kinds`)
}, 5)
void never
