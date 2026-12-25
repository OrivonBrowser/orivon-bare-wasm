// Intl.Collator and String.prototype.localeCompare: the order of names in eight languages under every option, what the objects look like, and errors.
const locales = [undefined, 'en', 'it', 'de', 'ja', 'ar', 'tr', 'sv', 'zh', 'de-u-co-phonebk', 'sv-u-kn-true', ['xx', 'fr']]
const names = [
  '', ' ', '_x', '-', 'a', 'A', 'b', 'á', 'Á', 'ä', 'å', 'z', 'Z', 'zebra', 'Zoo', 'ö', 'o', 'ø', 'ss', 'ß', 'æ', 'ae', 'ı', 'i', 'I', 'İ', 'ç', 'c', 'co-op', 'coop',
  'co op', '7', '007', '10', '9', 'track 1', 'Track 2', 'Track 10', 'e\u0301', 'é', 'лист', 'Лев', 'א', 'ب', 'أ', '日本', '中', '一', 'あ', 'ア', 'ｱ', '한', '😀', '\ud83d'
]
const options = [
  undefined, {}, { numeric: true }, { sensitivity: 'base' }, { sensitivity: 'accent' }, { sensitivity: 'case' }, { sensitivity: 'variant' }, { caseFirst: 'upper' },
  { caseFirst: 'lower' }, { ignorePunctuation: true }, { usage: 'search' }, { numeric: true, sensitivity: 'base' }, { collation: 'phonebk' }
]

for (const locale of locales) {
  for (const option of options) {
    const collator = new Intl.Collator(locale, option)
    const order = names.slice().sort(collator.compare)
    // Texts that are equal under an option keep the order they had, so where one group ends shows too.
    const signs = order.slice(1).map((name, i) => collator.compare(order[i], name)).join('')
    console.log(String(locale), JSON.stringify(option), order.map((name) => names.indexOf(name)).join(' '), signs)
    console.log(JSON.stringify(collator.resolvedOptions()))
    console.log(names.map((name) => name.localeCompare('i', locale, option)).join(''))
  }
}

const attempt = (what, f) => {
  try {
    console.log(what, f())
  } catch (err) {
    console.log(what, err.name, err.message, Object.getPrototypeOf(err) === globalThis[err.name].prototype)
  }
}
const describe = (object, keys = Reflect.ownKeys(object)) => keys.map((key) => {
  const { value, get, set, writable, enumerable, configurable } = Object.getOwnPropertyDescriptor(object, key)
  const what = typeof value === 'function' ? `${value.name}/${value.length}` : typeof value === 'string' ? value : typeof value
  return `${String(key)}: ${get ? `${get.name}/${get.length} ${set}` : what} ${writable} ${enumerable} ${configurable}`
}).join('\n')

const Collator = Intl.Collator
const collator = new Collator('en')
console.log(describe(Collator, ['length', 'name', 'prototype', 'supportedLocalesOf']))
console.log(describe(Collator.prototype, ['constructor', 'compare', 'resolvedOptions', Symbol.toStringTag]))
console.log(describe(globalThis, ['Intl']), Object.prototype.toString.call(Intl), Object.getPrototypeOf(Intl) === Object.prototype)
console.log(Object.prototype.toString.call(collator), Object.getPrototypeOf(collator) === Collator.prototype, Reflect.ownKeys(collator).length)
console.log(Collator('en') instanceof Collator, new Collator() instanceof Collator, collator.compare === collator.compare, collator.compare.length, JSON.stringify(collator.compare.name))
console.log(/\[native code\]/.test(Collator), /\[native code\]/.test(collator.compare), Collator.prototype.constructor === Collator)
class Mine extends Collator { get mine () { return this.compare('a', 'b') } }
console.log(new Mine('sv').mine, new Mine() instanceof Mine, Object.getPrototypeOf(Reflect.construct(Collator, [], Array)) === Array.prototype)

// What it calls of its arguments, and when.
const calls = []
const watched = new Proxy({ usage: 'sort', numeric: 1, sensitivity: { toString () { calls.push('toString'); return 'base' } } }, {
  get (target, key) { calls.push(`get ${String(key)}`); return target[key] },
  has (target, key) { calls.push(`has ${String(key)}`); return key in target }
})
console.log(JSON.stringify(new Collator('en', watched).resolvedOptions()), calls.splice(0).join())
new Collator(new Proxy(['de', 'en'], { get (target, key) { calls.push(`get ${String(key)}`); return target[key] }, has (target, key) { calls.push(`has ${String(key)}`); return key in target } }))
console.log(calls.splice(0).join())
console.log(collator.compare({ toString () { return 'b' } }, 'a'), collator.compare(), collator.compare(undefined, 'undefined'), collator.compare(10, 9), collator.compare(null, 'nulk'))
console.log('a'.localeCompare(), String.prototype.localeCompare.call(12, '11'), 'a'.localeCompare({ toString: () => 'b' }), 'résumé'.localeCompare('resume'), 'a'.localeCompare('b', []), 'ä'.localeCompare('z', ['sv', 'de']))

console.log(Collator.supportedLocalesOf(['de-at', 'xx', 'EN-us', 'en-US', 'zh-hant-tw']).join(), Collator.supportedLocalesOf('it').join(), Collator.supportedLocalesOf().length, Collator.supportedLocalesOf('sv', { localeMatcher: 'lookup' }).join())
for (const bad of ['x_y', '', 'en-', 'i', ['en', 'a b'], [1], [null], null, [undefined], Symbol('s'), ['de', Symbol('s')]]) attempt('locales', () => new Collator(bad).resolvedOptions().locale)
for (const odd of [1, true, {}, [], { length: 1, 0: 'it' }, { length: -1, 0: 'it' }, new String('it')]) attempt('odd locales', () => new Collator(odd).resolvedOptions().locale === new Collator(odd.length > 0 ? 'it' : undefined).resolvedOptions().locale)
for (const bad of [null, { usage: 'x' }, { usage: '' }, { localeMatcher: 'x' }, { collation: '' }, { collation: 'a_b' }, { caseFirst: 'x' }, { caseFirst: true }, { sensitivity: 'BASE' }, { sensitivity: Symbol('s') }, { get usage () { throw new TypeError('mine') } }]) attempt('options', () => new Collator('en', bad).resolvedOptions().locale)
for (const odd of [1, 'x', { numeric: 'false' }, { numeric: 0 }, { ignorePunctuation: '' }, { collation: 'nope' }, { usage: undefined }]) attempt('odd options', () => JSON.stringify(new Collator('en', odd).resolvedOptions()))
for (const self of [undefined, null, 1, 'x', {}, [], Collator.prototype, new (class Other {})()]) {
  attempt('compare of', () => Object.getOwnPropertyDescriptor(Collator.prototype, 'compare').get.call(self))
  attempt('resolvedOptions of', () => Collator.prototype.resolvedOptions.call(self))
}
attempt('localeCompare', () => String.prototype.localeCompare.call(undefined, 'a'))
attempt('localeCompare', () => 'a'.localeCompare('b', 'x_y'))
attempt('localeCompare', () => 'a'.localeCompare('b', 'en', { sensitivity: 'x' }))
attempt('localeCompare', () => 'a'.localeCompare(Symbol('s'), 'x_y'))
attempt('compare', () => collator.compare(Symbol('s'), 'a'))
try { new collator.compare('a', 'b') } catch (err) { console.log('new', err.name) }

// A comparison outlives its Collator, and many of them come and go.
const compares = []
for (let i = 0; i < 300; i++) compares.push(new Collator(i % 2 ? 'sv' : 'de').compare)
console.log(compares.slice(0, 4).map((compare) => compare('ä', 'z')).join())
console.log(names.slice().sort((a, b) => a.localeCompare(b)).join('|') === names.slice().sort(new Collator().compare).join('|'))
const long = 'abcdefghij'.repeat(3000)
console.log(collator.compare(long, long), collator.compare(long + 'a', long + 'b'), (long + 'é').localeCompare(long + 'e'))
