// What the two storage packages of a page share: one program, one watch on the page's `fs`, one set of locks. `connect` says how the program
// and the lock thread are started, once.
'use strict'

const path = require('path')
const fs = require('fs')
const { channelTo } = require('./channel.cjs')
const { watchFiles, shimFiles } = require('./files.cjs')
const { holderOver } = require('./lock-thread.cjs')
const { locksOver } = require('./locks.cjs')

const SHARED = Symbol.for('orivon.bare-wasm.storage')

/** `open`: the shim's table of open files, in a page; without it the page's `fs` is watched. */
function connect ({ program, thread, open }) {
  return (globalThis[SHARED] ??= (() => {
    const files = open === undefined ? watchFiles(fs, path.posix ?? path) : shimFiles(open, fs, path.posix ?? path)
    return { files, channel: channelTo(program), locks: locksOver(holderOver(thread), files) }
  })())
}

module.exports = { connect }
