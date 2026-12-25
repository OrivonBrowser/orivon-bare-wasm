// runs: all race then try from close map
// What the engine itself calls back: an iterator of Promise.all, a getter named then, Promise.try, Array.fromAsync and a closing iterator.
Bare.on('exit', (code) => { console.log('exit', code) })
const way = Bare.argv[2]
const iterable = { [Symbol.iterator]: () => ({ next () { Bare.exit(14) }, return () { console.log('never: return') } }) }
const ways = {
  all: () => Promise.all(iterable),
  race: () => Promise.race(iterable),
  then: () => Promise.resolve({ get then () { Bare.exit(14) } }),
  try: () => Promise.try(() => Bare.exit(14)),
  from: () => Array.fromAsync(iterable),
  close: () => new Map({ [Symbol.iterator]: () => ({ next: () => ({ get value () { Bare.exit(14) }, done: false }), return () { console.log('never: return') } }) }),
  map: () => Array.fromAsync([1], () => Bare.exit(14))
}
const promise = ways[way]()
if (way === 'from' || way === 'map') promise.catch(() => { console.log('never: rejected') })
else console.log('never: the next statement of ' + way)
