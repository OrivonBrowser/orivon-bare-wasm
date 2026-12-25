// Array.from, a getter, a sort callback and a generator: Bare.exit() passes through what calls the script back.
Bare.on('exit', (code) => console.log('exit', code))
function * g () { try { yield 1; Bare.exit(12) } finally { console.log('never: finally') } }
const o = { get x () { return [3, 1, 2].sort(() => Array.from(g())) } }
try { o.x } catch { console.log('never: catch') } finally { console.log('never: finally') }
console.log('never: after')
