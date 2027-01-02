// The storage packages of a page: `rocksdb-native` and `fs-native-extensions` over bare.wasm running page/storage/helper.js, started at the first
// call, and the page's own locks. The module the plugin writes for the build says where the site has them before it loads a package.
'use strict'

const { spawn } = require('child_process')
const { connect } = require('./shared.cjs')

/** `program` and `helper`: `{ url, sha256 }`. `address`: where the site has the plugin's files. */
const place = { address: '/orivon-plugins/orivon-bare-wasm/', program: undefined, helper: undefined, open: undefined }

const HOME = '/orivon/app'
const BUNDLE = `${HOME}/.orivon-storage.bundle`

function program () {
  const child = spawn(place.program.url, [BUNDLE], {
    argv0: 'bare',
    cwd: HOME,
    env: { HOME, TMPDIR: `${HOME}/tmp`, PWD: HOME },
    stdio: ['ignore', 'inherit', 'inherit', 'pipe'],
    inPage: { sha256: place.program.sha256, files: [{ path: BUNDLE, url: place.helper.url, sha256: place.helper.sha256 }] }
  })
  const ipc = child.stdio[3]
  return {
    write: (bytes) => { ipc.write(Buffer.from(bytes.buffer, bytes.byteOffset, bytes.byteLength)) },
    listen (data, ended) {
      const gone = (why) => { ended(Object.assign(new Error(`orivon-bare-wasm: the storage program ${why}`), { code: 'EIO' })) }
      ipc.on('data', data)
      ipc.on('error', () => {})
      child.on('error', (error) => { gone(`did not start: ${error.message}`) })
      child.on('exit', (code, signal) => { gone(`ended (${signal ?? code})`) })
    },
    hold () {}
  }
}

function thread () {
  const worker = new Worker(`${place.address}page-locks.js`)
  return {
    post: (message) => { worker.postMessage(message) },
    listen: (on) => { worker.onmessage = ({ data }) => { on(data) } },
    hold () {}
  }
}

const shared = () => connect({ program, thread, open: place.open })

function rocksdb () {
  const { bindingOf } = require('../rocksdb-native.cjs')
  const { lockOf } = require('./database-lock.cjs')
  const { channel, files, locks } = shared()
  return bindingOf(channel, { resolve: files.resolve, lockOf: (fd) => lockOf(files, locks, fd) })
}

function fsExtensions () {
  const { bindingOf } = require('../fs-native-extensions.cjs')
  const { channel, files, locks } = shared()
  // A lock that answers in the call needs the thread to be running already: it is started as the package is loaded.
  if (typeof SharedArrayBuffer === 'function') locks.start()
  return bindingOf(channel, files, locks)
}

/** Resolves once a lock can be asked for in the call. */
const locksReady = () => shared().locks.ready()

module.exports = { place, rocksdb, fsExtensions, locksReady }
