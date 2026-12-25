// runs: loop getter nested generator pattern map from all
// What is left by a throw closes its iterator with return(): Bare.exit() there ends the script, and no catch, finally or other return() runs.
Bare.on('exit', (code) => console.log('exit', code))
const never = (what) => { console.log('never:', what) }
const iterator = (end, values = [1, 2, 3]) => ({
  [Symbol.iterator] () { return this },
  next: () => ({ value: values.shift(), done: values.length === 0 }),
  ...end
})
const exits = (code) => iterator({ return () { console.log('return'); Bare.exit(code) } })

const ways = {
  loop () { for (const x of exits(3)) throw new Error('x' + x) },
  getter () {
    const it = iterator()
    Object.defineProperty(it, 'return', { get () { console.log('get return'); Bare.exit(4) } })
    for (const x of it) throw new Error('x' + x)
  },
  nested () {
    for (const x of iterator({ return () { never('the outer return'); return {} } })) {
      try { for (const y of exits(5)) throw new Error('x' + x + y) } catch { never('the inner catch') }
    }
  },
  generator () {
    const g = (function * () { try { for (const x of exits(6)) throw new Error('x' + x) } catch { never('the catch of the generator') } yield 1 })()
    g.next()
    never('after next()')
  },
  pattern () { const { x: [a = (() => { throw new Error('a') })()] } = { x: iterator({ return () { console.log('return'); Bare.exit(7) } }, [undefined, 1]) }; never(a) },
  map () { never(new Map(exits(8))) },
  from () { never(Array.from(exits(9), () => { throw new Error('x') })) },
  all () { Promise.resolve = () => { throw new Error('x') }; Promise.all(exits(10)).catch(() => never('the catch of the promise')) }
}

try { ways[Bare.argv[2]]() } catch { never('catch') } finally { never('finally') }
never('after')
