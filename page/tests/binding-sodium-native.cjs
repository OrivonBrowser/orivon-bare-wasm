// What stands in for sodium-native's binding.js in a test: the add-on of page/build.sh.
'use strict'
const { load } = require('./load.cjs')
const { bindingOf } = require('../../plugin/runtime/page/sodium-native.cjs')
module.exports = bindingOf(load('sodium-native'))
