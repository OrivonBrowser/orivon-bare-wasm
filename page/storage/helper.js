// The program behind a page's stand-ins for rocksdb-native and fs-native-extensions: Bare with the real add-ons, called over Bare.IPC. The page
// picks the number of each handle, so that a call that answers a handle at once natively answers at once there too.
// A message in is [reply, module, name, ...arguments]; `reply` numbers the callback that hears the answer, 0 where there is none.
// A message out is [reply, ...what the callback gets].
const Buffer = require('../../node_modules/bare-buffer')
// Bare has no encoders of its own, which wire.cjs writes text with.
globalThis.TextEncoder ??= class { encodeInto (text, into) { return { written: Buffer.from(into.buffer, into.byteOffset, into.byteLength).write(text) } } }
globalThis.TextDecoder ??= class { decode (bytes) { return Buffer.from(bytes.buffer, bytes.byteOffset, bytes.byteLength).toString() } }
const { encode, decoderOf } = require('../../plugin/runtime/page/storage/wire.cjs')
const rocksdb = require('../../node_modules/rocksdb-native/binding.js')
const fsext = require('../../node_modules/fs-native-extensions/binding.js')
const fs = require('bare-fs')

const ipc = Bare.IPC
const handles = new Map()
/** The buffer each batch and iterator was given, by its number. The add-on's memory for the operations is in it, so it is kept. */
const buffers = new Map()

function bufferOf (id, count, make) {
  let one = buffers.get(id)
  if (one === undefined || count > one.capacity) {
    let capacity = one?.capacity ?? 8
    while (capacity < count) capacity *= 2
    one = { capacity, memory: make(handles.get(id), capacity) }
    buffers.set(id, one)
  }
}

let pending = []
let pendingBytes = 0
function flush () {
  if (pending.length === 0) return
  const out = pending.length === 1 ? pending[0] : Buffer.concat(pending)
  pending = []
  pendingBytes = 0
  ipc.write(out)
}
function send (message) {
  const bytes = encode(message)
  if (pending.length === 0) queueMicrotask(flush)
  pending.push(bytes)
  pendingBytes += bytes.length
  if (pendingBytes > 1 << 20) flush()
}

const failure = (error) => Object.assign(error instanceof Error ? error : new Error(String(error)))

const views = (buffer) => (buffer instanceof ArrayBuffer ? Buffer.from(buffer) : buffer)

/** An operation of a batch, as [type, columnFamily, key or start, value or end]. */
function operation ([type, columnFamily, first, second]) {
  const one = { type, columnFamily: handles.get(columnFamily) }
  if (type === rocksdb.DELETE_RANGE) {
    one.start = views(first)
    one.end = views(second)
  } else {
    one.key = views(first)
    if (second !== undefined) one.value = views(second)
  }
  return one
}

const get = (id) => handles.get(id)
const snapshotOf = (id) => (id === undefined ? undefined : handles.get(id))

const calls = {
  rocksdb: {
    init (reply, id, args) {
      args[18] = args[18].map(views)
      handles.set(id, rocksdb.init(...args))
    },
    open (reply, db, path, columnFamilies) {
      const req = {}
      req.handle = rocksdb.open(get(db), {}, path, columnFamilies.map(get), -1, req, (error) => send([reply, error]))
    },
    close (reply, db) {
      const req = {}
      req.handle = rocksdb.close(get(db), req, (error) => send([reply, error]))
    },
    suspend: plain('suspend'),
    resume: plain('resume'),
    flushWal: plain('flushWal'),
    flush (reply, db, columnFamily) {
      const req = {}
      req.handle = rocksdb.flush(get(db), get(columnFamily), req, (error) => send([reply, error]))
    },
    compact (reply, db, columnFamily, ...options) {
      const req = {}
      req.handle = rocksdb.compact(get(db), get(columnFamily), ...options, req, (error) => send([reply, error]))
    },
    compactRange (reply, db, columnFamily, start, end, ...options) {
      const req = { start: views(start), end: views(end) }
      req.handle = rocksdb.compactRange(get(db), get(columnFamily), req.start, req.end, ...options, req, (error) => send([reply, error]))
    },
    approximateSize (reply, db, columnFamily, start, end, ...options) {
      const req = { start: views(start), end: views(end) }
      req.handle = rocksdb.approximateSize(get(db), get(columnFamily), req.start, req.end, ...options, req, (error, size) => send([reply, error, size]))
    },
    currentWalFile (reply, db) {
      const req = {}
      req.handle = rocksdb.currentWalFile(get(db), req, (...answer) => send([reply, ...answer]))
    },
    propertyGet (reply, db, columnFamily, name) {
      send([reply, null, rocksdb.propertyGet(get(db), get(columnFamily), name)])
    },
    statsLevelGet (reply, db) {
      send([reply, null, rocksdb.statsLevelGet(get(db))])
    },
    statsLevelSet (reply, db, level) {
      rocksdb.statsLevelSet(get(db), level)
    },
    columnFamilyInit (reply, id, args) {
      handles.set(id, rocksdb.columnFamilyInit(...args))
    },
    columnFamilyDestroy (reply, id) {
      rocksdb.columnFamilyDestroy(get(id))
      handles.delete(id)
    },
    readInit (reply, id) {
      handles.set(id, rocksdb.readInit())
      bufferOf(id, 8, rocksdb.readBuffer)
    },
    read (reply, db, id, operations, snapshot, asyncIO, fillCache) {
      bufferOf(id, operations.length, rocksdb.readBuffer)
      const batch = get(id)
      const ctx = { operations: operations.map(operation) }
      rocksdb.read(get(db), batch, ctx.operations, snapshotOf(snapshot), asyncIO, fillCache, ctx, (errors, values) => send([reply, errors, values]))
    },
    writeInit (reply, id) {
      handles.set(id, rocksdb.writeInit())
      bufferOf(id, 8, rocksdb.writeBuffer)
    },
    write (reply, db, id, operations, sync) {
      bufferOf(id, operations.length, rocksdb.writeBuffer)
      const batch = get(id)
      const ctx = { operations: operations.map(operation) }
      rocksdb.write(get(db), batch, ctx.operations, sync, ctx, (error) => send([reply, error]))
    },
    iteratorInit (reply, id) {
      handles.set(id, rocksdb.iteratorInit())
    },
    iteratorOpen (reply, db, id, columnFamily, gt, gte, lt, lte, reverse, keysOnly, snapshot, capacity, opened) {
      bufferOf(id, capacity, rocksdb.iteratorBuffer)
      const ctx = { bounds: [gt, gte, lt, lte].map(views) }
      rocksdb.iteratorOpen(get(db), get(id), get(columnFamily), ...ctx.bounds, reverse, keysOnly, snapshotOf(snapshot), ctx,
        (error) => send([opened, error]),
        (error) => send([ctx.closed, error]),
        (error, keys, values) => send([ctx.read, error, keys, values]))
      handles.set(-id, ctx)
    },
    iteratorRead (reply, id, count) {
      bufferOf(id, count, rocksdb.iteratorBuffer)
      handles.get(-id).read = reply
      rocksdb.iteratorRead(get(id), count)
    },
    iteratorClose (reply, id) {
      handles.get(-id).closed = reply
      rocksdb.iteratorClose(get(id))
    },
    snapshotCreate (reply, id, db) {
      handles.set(id, rocksdb.snapshotCreate(get(db)))
    },
    snapshotDestroy (reply, id) {
      rocksdb.snapshotDestroy(get(id))
      handles.delete(id)
    },
    /** A handle the page will not use again. */
    forget (reply, id) {
      handles.delete(id)
      handles.delete(-id)
      buffers.delete(id)
    }
  },
  // The page's descriptors are not this program's: a call names the file, which is open here only while it runs.
  fsext: {
    /** Nothing: a call that only starts the program. */
    start () {},
    trim: onFile('r+', (fd, req, done, offset, length) => fsext.trim(fd, offset, length, req, done)),
    sparse: onFile('r+', (fd, req, done) => fsext.sparse(fd, req, done)),
    getAttr: onFile('r', (fd, req, done, name) => fsext.getAttr(fd, name, req, done)),
    setAttr: onFile('r', (fd, req, done, name, value) => fsext.setAttr(fd, name, ...req.value(value), req, done)),
    removeAttr: onFile('r', (fd, req, done, name) => fsext.removeAttr(fd, name, req, done)),
    listAttrs: onFile('r', (fd, req, done) => fsext.listAttrs(fd, req, done)),
    swap (reply, from, to) {
      const req = {}
      req.handle = fsext.swap(from, to, req, function (error) { send([reply, error]) })
    }
  }
}

/** A call of `fs-native-extensions` on the file `path`. */
function onFile (flags, call) {
  return (reply, path, ...args) => {
    fs.open(path, flags, (error, fd) => {
      if (error) return send([reply, failure(error)])
      const done = (failed, result) => {
        fs.close(fd, () => send([reply, failed ?? null, result]))
      }
      const req = {
        // The bytes have to live as long as the call, which the request does.
        value (bytes) {
          req.bytes = Buffer.from(bytes)
          return [req.bytes.buffer, req.bytes.byteOffset, req.bytes.byteLength]
        }
      }
      try {
        req.handle = call(fd, req, done, ...args)
      } catch (thrown) {
        done(failure(thrown))
      }
    })
  }
}

function plain (name) {
  return (reply, db) => {
    const req = {}
    req.handle = rocksdb[name](get(db), req, (error) => send([reply, error]))
  }
}

function onMessage ([reply, module, name, ...args]) {
  try {
    calls[module][name](reply, ...args)
  } catch (error) {
    if (reply === 0) send([0, name, failure(error)])
    else send([reply, ...(name === 'read' ? [args[2].map(() => failure(error)), []] : [failure(error)])])
  }
}

ipc.on('data', decoderOf(onMessage))
ipc.on('end', () => ipc.end())
send([0, 'ready'])
