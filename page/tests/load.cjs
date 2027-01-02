// load(name): the add-on build/page/<name>.node.wasm in Node, loaded as a page loads it (plugin/runtime/page/load.cjs), from a file.
'use strict'
const { readFileSync } = require('node:fs')
const { join } = require('node:path')
const { instantiate } = require('../../plugin/runtime/page/load.cjs')

exports.load = (name) => instantiate(name, readFileSync(join(process.env.PAGE_ADDONS ?? join(__dirname, '../../build/page'), `${name}.node.wasm`)))
