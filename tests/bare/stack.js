// The text of a stack: what stands before the frames, how many frames there are, and what Error offers beside.
const lines = (stack) => typeof stack === 'string' ? stack.split('\n').map((line) => line.replace(/^( +at ).*/, '$1...')) : stack
function deep (n) { return n === 0 ? new RangeError('deep') : deep(n - 1) }
function show (what, stack) { console.log(what, JSON.stringify(lines(stack))) }

show('limit', deep(30).stack)
class Mine extends Error { constructor (message) { super(message); this.name = 'Mine' } }
show('class', (() => { const e = deep.call(null, 20) && new Mine('x'); e.stack = e.stack.split('\n').slice(0, 1).join('\n'); return e.stack })())
const changed = new Error('one')
changed.message = 'two'
changed.name = 'Changed'
show('changed before', changed.stack.split('\n')[0])
changed.message = 'three'
show('changed after', changed.stack.split('\n')[0])
show('no message', new TypeError().stack.split('\n')[0])
show('two lines', new Error('a\nb').stack.split('\n').slice(0, 2))
show('engine', (() => { try { null.x } catch (err) { return err.stack.split('\n').length > 1 } })())
show('own', Object.keys(new Error('x')).concat(Object.prototype.hasOwnProperty.call(new Error('x'), 'stack')))

const o = { name: 'N', message: 'M' }
Error.captureStackTrace(o)
show('captured', o.stack.split('\n')[0])
function outer () { return inner() }
function inner () { const at = {}; Error.captureStackTrace(at, inner); return at.stack.split('\n')[1].includes('outer') }
show('above', outer())
const err = new Error('again')
Error.captureStackTrace(err)
show('of an error', err.stack.split('\n')[0])
show('Error', [Error.stackTraceLimit, typeof Error.prepareStackTrace, typeof Error.captureStackTrace, Error.captureStackTrace.length])
Error.stackTraceLimit = 2
show('two frames', deep(9).stack)
Error.stackTraceLimit = 0
show('none', deep(9).stack)
Error.stackTraceLimit = 'x'
show('not a number', deep(9).stack)
delete Error.stackTraceLimit
show('deleted', deep(9).stack)
Error.stackTraceLimit = 3
const poisoned = new Error('p')
Object.defineProperty(poisoned, 'message', { get () { throw new Error('no') } })
show('poisoned', poisoned.stack)
try { Error.captureStackTrace(1) } catch (e) { console.log(e.name) }
Error.captureStackTrace(Object.freeze({ a: 1 }), () => {})
