// Endless recursion by every way a script has: each ends in an error it can catch, and the program goes on.
// All of it is one function, so that a thread can be given its text.
module.exports = function make () {
  const deep = (n) => { let a = []; for (let i = 0; i < n; i++) a = [a]; return a }
  const nested = (open, close, n = 100000) => open.repeat(n) + '1' + close.repeat(n)

  const ways = {
    call (count) { count(); ways.call(count) },
    locals (count, a = 1, b = 2) { count(); const o = { a, b }; return ways.locals(count, a + o.a, b + o.b) + a + b },
    construct (count) { class A { constructor () { count(); this.a = new A() } } new A() },
    derived (count) { class A {} class B extends A { constructor () { super(); count(); this.b = new B() } } new B() },
    getter (count) { const o = { get x () { count(); return this.x } }; o.x },
    toString (count) { const o = { toString () { count(); return `${o}` } }; String(o) },
    map (count) { [1].map(() => { count(); ways.map(count) }) },
    sort (count) { [1, 2].sort(() => { count(); ways.sort(count) }) },
    replace (count) { 'a'.replace(/a/, () => { count(); ways.replace(count) }) },
    apply (count) { count(); ways.apply.apply(null, arguments) },
    spread (count, ...rest) { count(); ways.spread(count, ...rest) },
    reflect (count) { count(); Reflect.apply(ways.reflect, null, [count]) },
    iterator (count) { const o = { [Symbol.iterator] () { count(); return [...o] } }; [...o] },
    generator (count) { function * g () { count(); yield * g() } g().next() },
    proxy (count) { const p = new Proxy({}, { get (o, key, self) { count(); return self[key] } }); p.x },
    proxies () { let p = {}; for (let i = 0; i < 100000; i++) p = new Proxy(p, {}); p.x },
    toJSON (count) { const o = { toJSON () { count(); return JSON.stringify({ o }) } }; JSON.stringify(o) },
    flat () { deep(100000).flat(Infinity) },
    join () { deep(100000).join() },
    parens () { new Function('return ' + nested('(', ')')) },
    arrays () { new Function('return ' + nested('[', ']')) },
    blocks () { new Function(nested('{', '}')) },
    functions () { new Function(nested('(function () {', '})', 20000)) },
    not () { new Function('return ' + '!'.repeat(100000) + '1') },
    template () { new Function('return ' + nested('`${', '}`', 20000)) },
    assignment () { new Function('let a; ' + 'a='.repeat(100000) + '1') },
    regexp () { new RegExp('['.repeat(100000) + 'a' + ']'.repeat(100000), 'v') }
  }

  return async function run (where) {
    for (const [name, way] of Object.entries(ways)) {
      let depth = 0
      try { way(() => { depth++ }) } catch (err) {
        console.log(where, name, err.name, err.message.includes('Maximum call stack size exceeded'), depth === 0 || depth > 100, err.stack.split('\n').length <= 11)
      }
    }
    let depth = 0
    const f = async () => { depth++; await f() }
    await f().catch((err) => console.log(where, 'async', err.name, err.message, depth > 100))
  }
}
