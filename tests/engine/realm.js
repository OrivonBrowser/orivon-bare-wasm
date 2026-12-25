// The realm an object was made in, as V8 answers it: where the code ran that made it, whatever its prototype is and was, and whatever was added to it since.
const Realm = require('bare-realm')
const realm = new Realm()
const there = realm.evaluate('globalThis')
const whose = (value) => { const global = Realm.globalOf(value); return global === globalThis ? 'here' : global === there ? 'there' : String(global) }

const made = {
  object: '({})',
  'object without a prototype': 'Object.create(null)',
  'the same with a property': 'Object.assign(Object.create(null), { a: 1 })',
  array: '[1]',
  function: '(function () {})',
  arrow: '(() => 1)',
  'async function': '(async () => 1)',
  'bound function': '(function () {}).bind(null)',
  'built-in function': 'Array.prototype.push',
  class: '(class A {})',
  instance: 'new (class A { a = 1 })()',
  'regular expression': '/a/',
  match: '"abc".match(/b/)',
  date: 'new Date(0)',
  error: 'new Error("a")',
  Map: 'new Map()',
  promise: 'Promise.resolve(1)',
  ArrayBuffer: 'new ArrayBuffer(8)',
  Uint8Array: 'new Uint8Array(8)',
  generator: '(function * () {})()',
  arguments: '(function () { return arguments })()',
  'symbol object': 'Object(Symbol())',
  Proxy: 'new Proxy({}, {})',
  'global object': 'globalThis',
  'Object.prototype': 'Object.prototype',
  'parsed JSON': 'JSON.parse("{}")',
  'object of many properties': '(() => { const o = {}; for (let i = 0; i < 2000; i++) o["k" + i] = i; for (let i = 0; i < 1990; i++) delete o["k" + i]; return o })()'
}
let wrong = 0
const is = (name, value, wanted) => { const got = whose(value); if (got !== wanted) { wrong++; console.log(`${name}: ${got}, not ${wanted}`) } }
for (const [name, code] of Object.entries(made)) {
  is(`${name} made here`, (0, eval)(code), 'here')
  is(`${name} made there`, realm.evaluate(code), 'there')
}

const foreign = realm.evaluate('({ in: 1 })')
is('made here, its prototype from there', Object.create(foreign), 'here')
const moved = {}
is('its prototype changed to one from there', Object.setPrototypeOf(moved, foreign), 'here')
const bare = Object.setPrototypeOf(realm.evaluate('({ a: 1 })'), null)
is('made there, its prototype taken away here', bare, 'there')
bare.b = 2
is('and a property added here', bare, 'there')
is('made by a function from there', realm.evaluate('(() => ({}))')(), 'there')
is('made by an Array from there', new (realm.evaluate('Array'))(3), 'there')
is('a copy made here of an array from there', Array.prototype.slice.call(realm.evaluate('[1, 2]')), 'here')
for (const value of [1, 'a', undefined, null]) is(String(value), value, 'null')

const second = new Realm()
if (Realm.globalOf(second.evaluate('({})')) !== second.evaluate('globalThis')) { wrong++; console.log('an object of a second realm is not of it') }
console.log(String(globalThis), String(there))
console.log(Realm.isFrom(second.evaluate('({})'), second.evaluate('globalThis')), Realm.isFrom({}, there))

// What a script throws comes out whole, and names the file and line it was given.
const thrown = []
for (let i = 0; i < 200; i++) {
  realm.evaluate('new Error().stack', { filename: 'script.js', offset: 10 })
  for (const code of ['let a = ;', '\nthrow new Error("mine")']) {
    try { realm.evaluate(code, { filename: 'script.js', offset: 10 }) } catch (err) { thrown.push(err) }
  }
}
const whole = thrown.filter((err, i) => i % 2 === 0
  ? err.name === 'SyntaxError' && err.stack.startsWith(`SyntaxError: ${err.message}\n`)
  : /^Error: mine\n    at script\.js:12:\d+\n/.test(err.stack)) // the engines count columns otherwise
console.log('thrown', thrown.length, 'whole', whole.length)
console.log(wrong === 0 ? 'every object is of its realm' : `${wrong} wrong`)
