// The binding of `sodium-native` on the page's own thread: what its `binding.js` answers elsewhere, over the package's own `binding.cc` and libsodium
// as WebAssembly (page/build.sh).
'use strict'

const { copiesOf } = require('./copies.cjs')
const { connect } = require('./host.cjs')

/** What `sodium_malloc` fills memory with. */
const GARBAGE = 0xdb

/**
 * @param {any} addon the add-on, loaded
 * @param {object} [given] `connect`'s
 */
function bindingOf (addon, given) {
  const run = copiesOf(connect(addon, given).memory)
  const binding = {}
  for (const [name, value] of Object.entries(addon)) {
    if (name === 'page') continue
    if (typeof value !== 'function') binding[name] = value
    // The first buffer of each is where it answers, but for a check, which answers yes or no.
    else if (name.endsWith('_async')) binding[name] = (...args) => run(value, args, { later: true, written: name.includes('_verify_') ? [] : [0] })
    else binding[name] = (...args) => run(value, args)
  }

  // A page can neither keep memory from being written to disk nor protect it: these say yes, so that a program that asks goes on.
  return Object.assign(binding, {
    sodium_mlock: () => 0,
    sodium_munlock (view) {
      new Uint8Array(view.buffer, view.byteOffset, view.byteLength).fill(0)
      return 0
    },
    sodium_malloc: (size) => new Uint8Array(size).fill(GARBAGE).buffer,
    sodium_free (buffer) {
      if (buffer.byteLength === 0) return
      new Uint8Array(buffer).fill(0)
      buffer.transfer(0)
    },
    sodium_mprotect_noaccess: () => 0,
    sodium_mprotect_readonly: () => 0,
    sodium_mprotect_readwrite: () => 0
  })
}

module.exports = { bindingOf }
