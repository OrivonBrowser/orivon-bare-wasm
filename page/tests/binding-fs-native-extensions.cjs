// What stands in for fs-native-extensions' binding.js in a test, as a page has it.
'use strict'
const { channel, files, locks } = require('./storage-node.cjs')
const { bindingOf } = require('../../plugin/runtime/page/fs-native-extensions.cjs')
module.exports = bindingOf(channel, files, locks)
