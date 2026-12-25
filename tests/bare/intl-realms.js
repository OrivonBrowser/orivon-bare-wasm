// Intl in a thread, near the end of the stack, after thousands of objects, and first used by a script that broke the built-in objects before.
const run = `
  const at = 1711846800000
  console.log('thread', new Intl.NumberFormat('de').format(1234.5), 'ä'.localeCompare('z', 'sv'), new Date(at).toLocaleString('it', { timeZone: 'UTC' }), typeof Intl)
  const compare = new Intl.Collator('sv').compare
  Bare.Thread.self.compare = compare
  console.log(['z', 'ö', 'a'].sort(compare).join())
`
if (typeof Bare === 'object') {
  const threads = [new Bare.Thread('/a.js', run)]
  threads[0].join()
  new Bare.Thread('/b.js', run).join()
} else {
  for (let i = 0; i < 2; i++) console.log(`thread 1.234,5 1 ${new Date(1711846800000).toLocaleString('it', { timeZone: 'UTC' })} object\na,z,ö`)
}

// How deep it goes is the engine's own; that it ends in a RangeError and that Intl works after it is not.
let deepest = 0
const down = (n) => { deepest = n; 'a'.localeCompare('b'); new Intl.NumberFormat('en').format(n); down(n + 1) }
try { down(0) } catch (err) { console.log(err.name, err.message, deepest > 100) }
console.log('a'.localeCompare('b'), (1234.5).toLocaleString('de'))

// Dropped objects give back what the host opened for them, in a circle too.
for (let i = 0; i < 20000; i++) { const format = new Intl.PluralRules('en'); if (i % 2) format.self = format }
const kept = []
for (let i = 0; i < 200; i++) kept.push(new Intl.NumberFormat('en', { minimumFractionDigits: i % 20 }).format)
console.log(kept[3](1), kept[199](1))

// The functions and objects of the language, replaced before the first use of what is below.
const print = console.log.bind(console)
const { defineProperty } = Object
const boom = () => { throw new Error('a method of a script was called') }
const saved = []
const spoil = (object, key, value) => { saved[saved.length] = [object, key, Object.getOwnPropertyDescriptor(object, key)]; defineProperty(object, key, { value, configurable: true, writable: true }) }
const names = ['locale', 'locales', 'options', 'numeric', 'usage', 'style', 'toJSON', 'variants', 'script', 'isWordLike', 0, 1]
const methods = ['push', 'map', 'join', 'forEach', 'slice', 'concat', Symbol.iterator]
for (let i = 0; i < methods.length; i++) spoil(Array.prototype, methods[i], boom)
const texts = ['concat', 'slice', 'split', 'replace', 'toString', Symbol.iterator]
for (let i = 0; i < texts.length; i++) spoil(String.prototype, texts[i], boom)
spoil(JSON, 'parse', boom)
spoil(JSON, 'stringify', boom)
spoil(globalThis, 'RangeError', boom)
spoil(globalThis, 'TypeError', boom)
for (let i = 0; i < names.length; i++) defineProperty(Object.prototype, names[i], { get: boom, set: boom, configurable: true })
let results
try {
  const text = (f) => { try { return f() } catch (err) { return err.message } }
  results = {
    __proto__: null,
    a: text(() => new Intl.DateTimeFormat('de', { __proto__: null, timeZone: 'UTC' }).format(0)),
    b: text(() => new Intl.RelativeTimeFormat('de').format(-3, 'day')),
    c: text(() => new Intl.Locale('it-IT').region),
    d: text(() => new Intl.Locale('it').script),
    e: text(() => new Intl.Segmenter('en').segment('ab').containing(1).segment),
    f: text(() => new Intl.Segmenter('en').segment('ab')[Symbol.iterator]().next().value.segment),
    g: text(() => 'a'.localeCompare('b', 'fr')),
    h: text(() => (0.5).toLocaleString('it')),
    i: text(() => 'i'.toLocaleUpperCase('tr')),
    j: text(() => new Intl.Collator('en', { __proto__: null, usage: 'x' })),
    k: text(() => Intl.getCanonicalLocales('EN-us')[0]),
    l: text(() => new Intl.DisplayNames('it', { __proto__: null, type: 'region' }).of('DE')),
    m: text(() => new Intl.DurationFormat('en').format({ __proto__: null, hours: 2 }))
  }
} finally {
  for (let i = 0; i < names.length; i++) delete Object.prototype[names[i]]
  for (let i = saved.length - 1; i >= 0; i--) defineProperty(saved[i][0], saved[i][1], saved[i][2])
}
for (const key in results) print(key, results[key])

globalThis.Intl = 5
console.log(Intl, delete globalThis.Intl, typeof Intl, 'a'.localeCompare('b'), (1.5).toLocaleString('de'))
