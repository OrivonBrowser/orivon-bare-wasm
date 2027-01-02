// What stands in for rabin-native's binding in a test: the add-on of page/build.sh.
'use strict'
const { load } = require('./load.cjs')
const { bindingOf } = require('../../plugin/runtime/page/rabin-native.cjs')
module.exports = bindingOf(load('rabin-native'))
