// The binding of `quickbit-native` on the page's own thread, over the package's own `binding.cc` and libquickbit as WebAssembly (page/build.sh).
'use strict'

const { copiesOf } = require('./copies.cjs')
const { Memory } = require('./memory.cjs')

/** What each function writes, by its place among the arguments. */
const WRITTEN = { set: [0], fill: [0], clear: [0], index_init: [0], index_init_sparse: [0], index_update: [0], index_update_sparse: [0] }
/** One bit is in one byte of the field, so that alone is copied. */
const byteOf = (field, bit) => field.subarray(bit >> 3, (bit >> 3) + 1)

/** @param {any} addon the add-on, loaded */
function bindingOf (addon) {
  const run = copiesOf(new Memory(addon.page))
  const binding = { sizeof_quickbit_index_t: addon.sizeof_quickbit_index_t }
  for (const [name, call] of Object.entries(addon)) {
    if (typeof call === 'function') binding[name] = (...args) => run(call, args, { written: WRITTEN[name.slice('quickbit_napi_'.length)] ?? [] })
  }
  return Object.assign(binding, {
    quickbit_napi_get: (field, bit) => run(addon.quickbit_napi_get, [byteOf(field, bit), bit & 7], { written: [] }),
    quickbit_napi_set: (field, bit, value) => run(addon.quickbit_napi_set, [byteOf(field, bit), bit & 7, value], { written: [0] })
  })
}

module.exports = { bindingOf }
