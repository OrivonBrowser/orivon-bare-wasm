// The first call of next() runs the generator up to its first yield before next() returns.
Bare.on('exit', (code) => console.log('exit', code))
async function * numbers () { Bare.exit(10) }
numbers().next().catch(() => { console.log('never: rejected'); Bare.exit(1) })
console.log('never: the next statement')
