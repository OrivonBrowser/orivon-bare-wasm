// What stands in for quickbit-native's binding in a test: the add-on of page/build.sh.
'use strict'
const { load } = require('./load.cjs')
const { bindingOf } = require('../../plugin/runtime/page/quickbit-native.cjs')
module.exports = bindingOf(load('quickbit-native'))
