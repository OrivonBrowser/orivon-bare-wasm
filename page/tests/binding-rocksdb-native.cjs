// What stands in for rocksdb-native's binding.js in a test, as a page has it.
'use strict'
const { channel, files, locks } = require('./storage-node.cjs')
const { bindingOf } = require('../../plugin/runtime/page/rocksdb-native.cjs')
const { lockOf } = require('../../plugin/runtime/page/storage/database-lock.cjs')
module.exports = bindingOf(channel, { resolve: files.resolve, lockOf: (fd) => lockOf(files, locks, fd) })
