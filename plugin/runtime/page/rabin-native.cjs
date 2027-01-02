// The binding of `rabin-native` on the page's own thread, over the package's own `binding.c` and librabin as WebAssembly (page/build.sh).
//
// A chunker's handle is an ArrayBuffer the add-on makes and keeps a structure in. Node-API has a copy of it on each side and brings the page's to the add-on at
// each call, so what the add-on wrote is brought back after each.
'use strict'

const { copiesOf } = require('./copies.cjs')
const { Memory } = require('./memory.cjs')

/** @param {any} addon the add-on, loaded */
function bindingOf (addon) {
  const run = copiesOf(new Memory(addon.page))
  /** The answer of `call`, after which the page has what `handle` holds. */
  const keeping = (handle, answer) => { addon.page.written(handle); return answer }
  return {
    init (min, max) { const handle = addon.init(min, max); return keeping(handle, handle) },
    push: (handle, buffer, offset, length) => keeping(handle, run((data, at, size) => addon.push(handle, data, at, size), [buffer, offset, length], { written: [] })),
    end: (handle) => keeping(handle, addon.end(handle)),
    lastChunk: (handle) => addon.lastChunk(handle)
  }
}

module.exports = { bindingOf }
