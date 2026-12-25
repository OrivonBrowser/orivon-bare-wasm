// Error.prepareStackTrace(): what it is given, when it is asked, and what the callers of today do with it.
const short = (value) => typeof value === 'string' ? value.replace(/^.*\/(?=stack-sites)/, '').replace(/:\d+(?=\)?$)/, '') : value
const keep = Error.prepareStackTrace
function sites (make) {
  Error.prepareStackTrace = (err, sites) => sites
  const { stack } = make()
  Error.prepareStackTrace = keep
  return stack
}
function named () { return new Error('x') }
const list = sites(named)
const [first] = list
console.log(Array.isArray(list), first.constructor.name, Object.keys(first).length, Object.getOwnPropertyNames(Object.getPrototypeOf(first)).sort().join())
console.log(first.getFunctionName(), short(first.getFileName()), first.getLineNumber(), typeof first.getColumnNumber(), short(String(first)))
console.log(first.isNative(), first.isEval(), first.isToplevel(), first.isConstructor(), first.getEvalOrigin(), first.getTypeName(), first.getMethodName())
console.log(list[1].getFunctionName(), short(list[1].getFileName()), list[1].getLineNumber())

let asked = 0
Error.prepareStackTrace = (err, sites) => { asked++; return `${err.name} of ${sites.length > 1}` }
const err = new RangeError('later')
console.log(asked, err.stack, err.stack, asked)
const o = {}
Error.captureStackTrace(o, named)
console.log(o.stack, asked)
Error.prepareStackTrace = () => { throw new TypeError('refuses') }
try { new Error('y').stack } catch (thrown) { console.log(thrown.name, thrown.message) }
Error.prepareStackTrace = 'not a function'
console.log(new Error('z').stack.split('\n')[0])
Error.prepareStackTrace = undefined

// As callsites, depd and brittle do.
function origin (above) {
  const { prepareStackTrace } = Error
  Error.prepareStackTrace = (_, stack) => stack[0].getFunctionName() === '[no]' ? null : stack[0]
  const at = {}
  Error.captureStackTrace(at, above)
  const { stack: top } = at
  Error.prepareStackTrace = prepareStackTrace
  return top
}
function check () { return origin(check) }
function test () { return check() }
console.log(test().getFunctionName(), test().getLineNumber())
