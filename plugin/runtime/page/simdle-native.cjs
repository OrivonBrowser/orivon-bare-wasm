// The binding of `simdle-native` on the page's own thread, over the package's own `binding.cc` and libsimdle as WebAssembly (page/build.sh).
'use strict'

const { copiesOf } = require('./copies.cjs')
const { Memory } = require('./memory.cjs')

/** What answers a number, or yes or no, and so writes nothing. */
const ANSWERS = /_(?:allo|allz|sum)_/

/** @param {any} addon the add-on, loaded */
function bindingOf (addon) {
  const run = copiesOf(new Memory(addon.page))
  // Every other function writes where its last argument is.
  return Object.fromEntries(Object.entries(addon).filter(([, call]) => typeof call === 'function').map(([name, call]) => [name, (...args) => run(call, args, { written: ANSWERS.test(name) ? [] : [args.length - 1] })]))
}

module.exports = { bindingOf }
