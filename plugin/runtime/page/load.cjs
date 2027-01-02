// Loads an add-on of the page's own thread: Node-API over WebAssembly is emnapi's, and the little the C library asks of WASI is here. orivon-shim loads
// add-ons too (`process.dlopen`), but outside an Electron app a bundle that reaches its loader holds every Node module the shim has, twenty megabytes.
//
// A package is required in the middle of a program's first line of code, so everything is done at once: the file comes by a request that waits, and a
// page compiles a module of up to 8 MB in the call.
'use strict'

const { instantiateNapiModuleSync } = require('@emnapi/core')
const { getDefaultContext } = require('@emnapi/runtime')

/** Where the site has the add-ons: the module the plugin writes for the build says it before it loads a package. */
const place = { address: '/orivon-plugins/orivon-bare-wasm/', ports: undefined }

const OK = 0
const BADF = 8
const NOSYS = 52
/** What `crypto.getRandomValues` gives in one call. */
const RANDOM = 65536

/** The WASI calls these programs make: clocks, chance, the lines of a failed assertion, an end. They have no files and no arguments. */
function wasiFor (name) {
  let memory
  const view = () => new DataView(memory.buffer)
  const nothing = (count, size) => { view().setUint32(count, 0, true); view().setUint32(size, 0, true); return OK }
  let line = ''
  return {
    wasiImport: {
      environ_get: () => OK,
      environ_sizes_get: nothing,
      args_get: () => OK,
      args_sizes_get: nothing,
      clock_time_get (clock, _precision, at) {
        const ms = clock === 0 ? Date.now() : performance.now()
        view().setBigUint64(at, BigInt(Math.round(ms * 1000)) * 1000n, true)
        return OK
      },
      random_get (at, length) {
        for (let done = 0; done < length; done += RANDOM) crypto.getRandomValues(new Uint8Array(memory.buffer, at + done, Math.min(RANDOM, length - done)))
        return OK
      },
      fd_write (fd, list, count, written) {
        if (fd !== 1 && fd !== 2) return BADF
        let size = 0
        for (let i = 0; i < count; i++) {
          const length = view().getUint32(list + 8 * i + 4, true)
          line += new TextDecoder().decode(new Uint8Array(memory.buffer, view().getUint32(list + 8 * i, true), length).slice())
          size += length
        }
        const lines = line.split('\n')
        line = lines.pop()
        for (const one of lines) console.error(`${name}: ${one}`)
        view().setUint32(written, size, true)
        return OK
      },
      fd_close: () => OK,
      fd_seek: () => BADF,
      fd_fdstat_get: () => BADF,
      poll_oneoff: () => NOSYS,
      proc_exit (code) { throw new Error(`${name} ended with ${code}${line === '' ? '' : `: ${line}`}`) }
    },
    initialize (instance) {
      memory = instance.exports.memory
      instance.exports._initialize()
    },
    start () { throw new TypeError(`${name} is not a program that starts`) }
  }
}

/** The exports of the add-on whose WebAssembly is `bytes`. */
function instantiate (name, bytes) {
  const { napiModule } = instantiateNapiModuleSync(bytes, {
    context: getDefaultContext(),
    wasi: wasiFor(name),
    asyncWorkPoolSize: 0,
    overwriteImports: (imports) => ({ ...imports, env: { ...imports.env, ...imports.napi, ...imports.emnapi } })
  })
  return napiModule.exports
}

/** The bytes at `url`, in the call. A document may not say what it expects of such a request, so the bytes come as text that keeps each one. */
function fetchNow (url) {
  const request = new XMLHttpRequest()
  request.open('GET', url, false)
  request.overrideMimeType('text/plain; charset=x-user-defined')
  request.send()
  if (request.status !== 200) throw new Error(`orivon-bare-wasm: ${url} answered ${request.status}`)
  return Uint8Array.from(request.responseText, (one) => one.charCodeAt(0) & 0xff)
}

const load = (name) => instantiate(name, fetchNow(`${place.address}${name}.node.wasm`))

module.exports = { place, load, instantiate }
