// What --expose-gc gives: gc() in every realm and thread, as V8's.
const Realm = require('bare-realm')

const { writable, enumerable, configurable } = Object.getOwnPropertyDescriptor(globalThis, 'gc') ?? {}
console.log('gc', typeof gc, writable, enumerable, configurable)
if (typeof gc === 'function') {
  console.log('in a realm', new Realm().evaluate('typeof gc'))
  new Bare.Thread(__filename, 'console.log("in a thread", typeof gc)').join()
  console.log('returns', gc(), gc({ type: 'minor' }), gc({ type: 'major', execution: 'sync' }), gc(true))
  try { gc({ get type () { throw new Error('mine') } }) } catch (err) { console.log('throws', err.message) }

  const registry = globalThis.registry = new FinalizationRegistry((name) => console.log('finalized', name))
  const drop = (name) => { const a = {}; a.self = { a }; registry.register(a, name); return new WeakRef(a) }
  const turn = () => new Promise((resolve) => setTimeout(resolve, 10))
  ;(async () => {
    for (const [name, options] of [['a cycle', undefined], ['a young cycle', { type: 'minor' }]]) {
      const ref = drop(name)
      await turn() // a WeakRef holds its object until the script that made it ended
      gc(options)
      console.log('collected', ref.deref())
      await turn()
    }
    const later = gc({ execution: 'async' })
    console.log('a promise', later instanceof Promise, await later)
  })()
}
