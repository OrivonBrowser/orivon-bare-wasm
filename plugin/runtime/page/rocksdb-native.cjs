// What `rocksdb-native`'s own JavaScript calls its binding, over the real binding in another program (storage/channel.cjs). A handle is a number
// picked here, so the calls that make one answer at once, as natively.
'use strict'

// The add-on's numbers of the kinds of operation. A read's and a write's are counted apart, so two are 1.
const GET = 1
const PUT = 1
const DELETE = 2
const DELETE_RANGE = 3

const errorOf = (error) => error ?? null

/** What natively throws in the call, for a path or a name the add-on cannot take. */
function checkText (text, what, most) {
  if (text.includes('\0')) throw new TypeError(`${what} must not contain null bytes`)
  if (most !== undefined && new TextEncoder().encode(text).length >= most) throw Object.assign(new Error('name too long'), { code: 'ENAMETOOLONG' })
}
/** The longest path the add-on takes. */
const PATH_MAX = 4096

/**
 * @param {ReturnType<import('./storage/channel.cjs').channelTo>} channel
 * @param {{ resolve (path: string): string, lockOf (fd: number): { release (): Promise<void>, suspend (): void, resume (done: (error: Error | null) => void): void } }} files
 * the page's files: the absolute path the program is given, and the lock of the descriptor the database is handed.
 */
function bindingOf (channel, files) {
  let lastHandle = 0
  const handle = () => ++lastHandle
  /** The handle's number is let go of with the program's once the page's own object is collected. */
  const collected = new FinalizationRegistry((id) => { channel.tell('rocksdb', 'forget', id) })
  const wrap = (fields = {}) => {
    const object = { id: handle(), ...fields }
    collected.register(object, object.id)
    return object
  }

  /** Asks for one answer that `done` hears as an error or nothing. */
  const simply = (ctx, done, name, ...args) => {
    channel.ask(channel.expect((error) => { done.call(ctx, errorOf(error)) }), 'rocksdb', name, ...args)
  }

  const answered = (req, done, name, ...args) => {
    channel.ask(channel.expect((error, ...rest) => { done.call(req, errorOf(error), ...rest) }), 'rocksdb', name, ...args)
  }

  const operationsOf = (operations) => operations.map((one) => {
    const type = one.type
    if (type === DELETE_RANGE) return [type, one.columnFamily.id, one.start, one.end]
    return [type, one.columnFamily.id, one.key, one.value]
  })

  return {
    GET,
    PUT,
    DELETE,
    DELETE_RANGE,

    init (...args) {
      const db = wrap({ lock: undefined })
      channel.tell('rocksdb', 'init', db.id, args)
      return db
    },
    open (db, self, path, columnFamilies, lock, req, onopen) {
      db.lock = lock >= 0 ? files.lockOf(lock) : undefined
      try {
        checkText(path, 'Path', PATH_MAX)
      } catch (error) {
        db.lock?.release()
        throw error
      }
      channel.ask(channel.expect((error) => {
        const answer = () => { onopen.call(req, errorOf(error)) }
        if (error && db.lock !== undefined) db.lock.release().then(answer)
        else answer()
      }), 'rocksdb', 'open', db.id, files.resolve(path), columnFamilies.map((one) => one.id))
    },
    close (db, req, onclose) {
      channel.ask(channel.expect((error) => {
        const answer = () => { onclose.call(req, errorOf(error)) }
        if (db.lock === undefined) answer()
        else db.lock.release().then(answer)
      }), 'rocksdb', 'close', db.id)
    },
    suspend (db, req, done) {
      channel.ask(channel.expect((error) => {
        if (!error) db.lock?.suspend()
        done.call(req, errorOf(error))
      }), 'rocksdb', 'suspend', db.id)
    },
    resume (db, req, done) {
      const resume = (error) => {
        if (error) done.call(req, error)
        else answered(req, done, 'resume', db.id)
      }
      if (db.lock === undefined) resume(null)
      else db.lock.resume(resume)
    },
    flushWal (db, req, done) { answered(req, done, 'flushWal', db.id) },
    flush (db, columnFamily, req, done) { answered(req, done, 'flush', db.id, columnFamily.id) },
    compact (db, columnFamily, exclusive, policy, cutoff, bottommost, req, done) {
      answered(req, done, 'compact', db.id, columnFamily.id, exclusive, policy, cutoff, bottommost)
    },
    compactRange (db, columnFamily, start, end, exclusive, policy, cutoff, bottommost, req, done) {
      answered(req, done, 'compactRange', db.id, columnFamily.id, start, end, exclusive, policy, cutoff, bottommost)
    },
    approximateSize (db, columnFamily, start, end, memtables, files_, margin, req, done) {
      answered(req, done, 'approximateSize', db.id, columnFamily.id, start, end, memtables, files_, margin)
    },
    currentWalFile (db, req, done) { answered(req, done, 'currentWalFile', db.id) },
    // Natively these two answer in the call. Their callers await them, so a promise serves.
    propertyGet (db, columnFamily, name) {
      return new Promise((resolve, reject) => {
        channel.ask(channel.expect((error, value) => { error ? reject(error) : resolve(value) }, reject), 'rocksdb', 'propertyGet', db.id, columnFamily.id, name)
      })
    },
    statsLevelGet (db) {
      return new Promise((resolve, reject) => {
        channel.ask(channel.expect((error, value) => { error ? reject(error) : resolve(value) }, reject), 'rocksdb', 'statsLevelGet', db.id)
      })
    },
    statsLevelSet (db, level) { channel.tell('rocksdb', 'statsLevelSet', db.id, level) },

    columnFamilyInit (...args) {
      checkText(args[0], 'Name')
      const family = wrap()
      channel.tell('rocksdb', 'columnFamilyInit', family.id, args)
      return family
    },
    columnFamilyDestroy (family) { channel.tell('rocksdb', 'columnFamilyDestroy', family.id) },

    readInit () {
      const batch = wrap()
      channel.tell('rocksdb', 'readInit', batch.id)
      return batch
    },
    readBuffer (batch) { return batch },
    read (db, batch, operations, snapshot, asyncIO, fillCache, ctx, onread) {
      const reply = channel.expect((errors, values) => {
        onread.call(ctx, errors.map((one) => one ?? undefined), values)
      }, (why) => { onread.call(ctx, operations.map(() => why), []) })
      channel.ask(reply, 'rocksdb', 'read', db.id, batch.id, operationsOf(operations), snapshot?.id, asyncIO, fillCache)
    },
    writeInit () {
      const batch = wrap()
      channel.tell('rocksdb', 'writeInit', batch.id)
      return batch
    },
    writeBuffer (batch) { return batch },
    write (db, batch, operations, sync, ctx, onwrite) {
      simply(ctx, onwrite, 'write', db.id, batch.id, operationsOf(operations), sync)
    },

    iteratorInit () {
      const iterator = wrap({ capacity: 0 })
      channel.tell('rocksdb', 'iteratorInit', iterator.id)
      return iterator
    },
    iteratorBuffer (iterator, capacity) {
      iterator.capacity = capacity
      return iterator
    },
    iteratorOpen (db, iterator, columnFamily, gt, gte, lt, lte, reverse, keysOnly, snapshot, ctx, onopen, onclose, onread) {
      iterator.ctx = ctx
      iterator.onread = onread
      iterator.onclose = onclose
      const opened = channel.expect((error) => { onopen.call(ctx, errorOf(error)) })
      channel.ask(0, 'rocksdb', 'iteratorOpen', db.id, iterator.id, columnFamily.id, gt, gte, lt, lte, reverse, keysOnly, snapshot?.id, iterator.capacity, opened)
    },
    iteratorRead (iterator, count) {
      const { ctx, onread } = iterator
      const reply = channel.expect((error, keys, values) => { onread.call(ctx, errorOf(error), keys, values) }, (why) => { onread.call(ctx, why, [], []) })
      channel.ask(reply, 'rocksdb', 'iteratorRead', iterator.id, count)
    },
    iteratorClose (iterator) {
      const { ctx, onclose } = iterator
      channel.ask(channel.expect((error) => { onclose.call(ctx, errorOf(error)) }), 'rocksdb', 'iteratorClose', iterator.id)
    },

    snapshotCreate (db) {
      const snapshot = wrap()
      channel.tell('rocksdb', 'snapshotCreate', snapshot.id, db.id)
      return snapshot
    },
    snapshotDestroy (snapshot) { channel.tell('rocksdb', 'snapshotDestroy', snapshot.id) }
  }
}

module.exports = { bindingOf }
