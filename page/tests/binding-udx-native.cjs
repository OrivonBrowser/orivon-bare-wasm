// What stands in for udx-native's binding.js in a test: the add-on of page/build.sh. With LATER=1 its sockets open some time after they are bound, as a page's do.
// Their ports are ones no system hands out: these tests read a port as soon as it is bound, and one that another program holds changes after that.
'use strict'
const { load } = require('./load.cjs')
const { bindingOf } = require('../../plugin/runtime/page/udx-native.cjs')
module.exports = bindingOf(load('udx-native'), process.env.LATER ? { later: true, ports: [[20000, 29999]], sockets: require('./later-dgram.cjs') } : {})
