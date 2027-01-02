// `bare-module` 6 for a worker, over version 7, whose JavaScript and binding the program holds: the names of 6, each answered by what 7 has for it. 6 loads and
// resolves in the call where 7 has a function for each way, and its protocol has other methods. What 7 has nothing for throws by name where it is used.
// It stands where the package's index.js is, and version 7's own beside it (linked.js).
'use strict'

const linked = require('./linked-index.js')

const TYPES = { SCRIPT: 1, MODULE: 2, JSON: 3, BUNDLE: 4, ADDON: 5, BINARY: 6, TEXT: 7, ASSET: 8 }

const lost = (what) => { throw Object.assign(new Error(`bare-module 6: ${what} is not available: this worker runs version 7, which has nothing for it`), { code: 'ERR_ORIVON_NOT_APPLICABLE' }) }

/** What 7 has nothing for, of the methods a protocol of 6 may have. */
const UNASKED = ['preresolve', 'resolve', 'addon', 'asset']

class Protocol {
  constructor (methods = {}, context = null) {
    for (const name of UNASKED) if (typeof methods[name] === 'function') lost(`a protocol's ${name}()`)
    for (const name of ['postresolve', 'exists', 'read']) {
      const method = methods[name]
      if (typeof method === 'function') this[name] = context === null ? method.bind(this) : method.bind(this, context)
      else if (context !== null && typeof context[name] === 'function') this[name] = context[name]
    }
  }

  preresolve (specifier) { return specifier }
  postresolve (url) { return url }
  exists () { return false }
  read () { return null }
  addon (url) { return url }
  asset (url) { return url }
  extend (methods) { return new Protocol(methods, this) }
}

/** The runtime's own, which reads the worker's bundle and its files. */
const here = module.protocol
const main = new Protocol({
  // What a bundle of the app's own holds has no place among the worker's files.
  postresolve: (url) => (here.existsSync(url) ? here.resolveSync(url) : url),
  exists: (url) => here.existsSync(url),
  read: (url) => here.readSync(url)
})

const made = new WeakMap()
/** Version 7's protocol for one of 6. */
function protocolOf (protocol) {
  if (!(protocol instanceof Protocol)) return protocol
  if (!made.has(protocol)) made.set(protocol, new linked.Protocol({ resolve: (url) => protocol.postresolve(url), exists: (url) => protocol.exists(url, 0), read: (url) => protocol.read(url) }))
  return made.get(protocol)
}

// What a module of 6 says of itself and one of 7 does not. This copy of 7 is this package's alone.
Object.defineProperty(linked.prototype, 'type', { configurable: true, get () { return this._source.type } })
for (const name of ['defaultType', 'main', 'imports', 'builtins', 'conditions', 'cache']) Object.defineProperty(linked.prototype, name, { configurable: true, get: () => lost(`a module's ${name}`) })

const cache = Object.create(null)
/** The modules of a protocol of the app's own, where it names no cache: 6 keeps the ones of every protocol in one, which 7 refuses. */
const caches = new WeakMap([[main, cache]])

/** The cache of a graph that starts here. Version 7 keeps one to the graphs that reach as far as the first it was given to. */
function cacheOf ({ cache: given, protocol = main, ...rest }) {
  if (given !== undefined) return given
  if (!(protocol instanceof Protocol) || ['builtins', 'imports', 'resolutions', 'defaultType'].some((name) => rest[name] !== undefined)) return Object.create(null)
  if (!caches.has(protocol)) caches.set(protocol, Object.create(null))
  return caches.get(protocol)
}

/** The options of 7 for those of 6. A graph of the worker's own files takes what its bundle says of each import, where a file of it asks for an add-on that is linked in. */
function optionsOf ({ referrer, protocol, conditions, extensions, ...rest } = {}) {
  if (conditions !== undefined) lost('the option conditions')
  if (extensions !== undefined) lost('the option extensions')
  if (referrer !== undefined && referrer !== null) return { ...rest, referrer, ...(protocol === undefined ? {} : { protocol: protocolOf(protocol) }) }
  return { ...(protocol === undefined ? { resolutions: Object.create(module.resolutions) } : {}), ...rest, cache: cacheOf({ protocol, ...rest }), protocol: protocolOf(protocol ?? main) }
}

module.exports = exports = class Module {
  constructor () { lost('new Module()') }

  static get protocol () { return main }
  static get cache () { return cache }
  static [Symbol.hasInstance] (value) { return value instanceof linked }

  static load (url, source = null, opts = {}) {
    if (source !== null && typeof source === 'object' && !ArrayBuffer.isView(source) && typeof source.write !== 'function') {
      opts = source
      source = null
    }
    const options = optionsOf(opts)
    // 6 reads what it is told to load without asking whether it is there.
    const from = opts.referrer == null ? opts.protocol ?? main : undefined
    if (source === null && from instanceof Protocol && url.protocol !== 'builtin:' && !(url.href in options.cache)) source = from.read(url)
    return linked.loadSync(url, source, options)
  }

  static resolve (specifier, parentURL, opts = {}) {
    const { isImport = false, type, attributes, ...rest } = opts
    return linked.resolveSync(specifier, parentURL, isImport ? 'import' : 'require', optionsOf(rest))
  }

  static asset (specifier, parentURL, opts = {}) {
    return linked.resolveSync(specifier, parentURL, 'asset', optionsOf(opts))
  }
}

exports.Protocol = Protocol
exports.constants = { types: TYPES, get states () { return lost('constants.states') } }
exports.builtinModules = []
exports.isBuiltin = () => false
exports.createRequire = (parentURL, { module: given, ...opts } = {}) => linked.createRequire(parentURL, optionsOf(given === undefined ? opts : { ...opts, referrer: given }))
