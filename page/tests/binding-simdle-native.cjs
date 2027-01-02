// What stands in for simdle-native's binding in a test: the add-on of page/build.sh.
'use strict'
const { load } = require('./load.cjs')
const { bindingOf } = require('../../plugin/runtime/page/simdle-native.cjs')
module.exports = bindingOf(load('simdle-native'))
