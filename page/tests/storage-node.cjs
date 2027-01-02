// What the page's stand-ins start, in Node: the program over page/tests/storage-bridge.mjs, and the lock thread as a thread of Node. Node 24:
// it has Web Locks. Needs SHIM, page/storage/lay.sh and a program (BARE, else dist/bare.wasm).
'use strict'
const { spawn } = require('node:child_process')
const { join } = require('node:path')
const { Worker } = require('node:worker_threads')
const { connect } = require('../../plugin/runtime/page/storage/shared.cjs')
const { source } = require('../../plugin/runtime/page/storage/lock-thread.cjs')

const ROOT = join(__dirname, '../..')

function program () {
  const child = spawn(process.execPath, ['--experimental-wasm-exnref', '--no-warnings', join(__dirname, 'storage-bridge.mjs'), '/', process.env.BARE ?? join(ROOT, 'dist/bare.wasm'), join(ROOT, 'build/storage/page/storage/helper.js')], { stdio: ['pipe', 'pipe', 'inherit'] })
  return {
    write: (bytes) => { child.stdin.write(bytes) },
    listen: (data, ended) => {
      child.stdout.on('data', data)
      child.on('exit', (code, signal) => { ended(Object.assign(new Error(`orivon-bare-wasm: the storage program ended (${signal ?? code})`), { code: 'EIO' })) })
    },
    hold: (on) => { for (const one of [child, child.stdin, child.stdout]) on ? one.ref() : one.unref() }
  }
}

function thread () {
  const worker = new Worker(source, { eval: true })
  return {
    post: (message) => { worker.postMessage(message) },
    listen: (on) => { worker.on('message', on) },
    hold: (on) => { on ? worker.ref() : worker.unref() }
  }
}

module.exports = connect({ program, thread })
