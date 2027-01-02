// The binding of `crc-native` on the page's own thread, over the package's own `binding.c` and libcrc as WebAssembly (page/build.sh).
'use strict'

const { copiesOf } = require('./copies.cjs')
const { Memory } = require('./memory.cjs')

/** @param {any} addon the add-on, loaded */
function bindingOf (addon) {
  const run = copiesOf(new Memory(addon.page))
  return { crc32: (buffer) => run(addon.crc32, [buffer], { written: [] }) }
}

module.exports = { bindingOf }
