// What `fs-native-extensions`' own JavaScript calls its binding. A lock is the page's (storage/locks.cjs), since it is on a descriptor of the
// page's `fs`; everything else is done by the program that holds the real binding, on the file of the same name.
'use strict'

const DEVICE_ATTRIBUTE = /^(user\.)?device-file$/
const unsupported = (what) => () => {
  throw Object.assign(new Error(`orivon-bare-wasm: ${what} is not available in a page: its answer comes only later here. The form without "Sync" works`), { code: 'ENOTSUP' })
}

/**
 * @param {ReturnType<import('./storage/channel.cjs').channelTo>} channel
 * @param {ReturnType<import('./storage/files.cjs').watchFiles>} files
 * @param {ReturnType<import('./storage/locks.cjs').locksOver>} locks
 */
function bindingOf (channel, files, locks) {
  const later = (req, done, work) => {
    work.then((value) => { done.call(req, null, value) }, (error) => { done.call(req, error) })
    return req
  }
  /** One call of the program, on the files the descriptors are. */
  const ask = (name, ...args) => new Promise((resolve, reject) => {
    channel.ask(channel.expect((error, value) => { error ? reject(error) : resolve(value) }, reject), 'fsext', name, ...args)
  })
  const onFile = (req, done, fd, name, ...args) => later(req, done, new Promise((resolve) => { resolve(files.pathOf(fd)) }).then((file) => ask(name, file, ...args)))

  const wait = (exclusive) => (fd, offset, length, shared, req, done) => later(req, done, locks.lock(fd, offset, length, exclusive ?? shared))

  return {
    // The last argument says whether the lock is exclusive.
    tryLock: (fd, offset, length, exclusive) => locks.tryLock(fd, offset, length, exclusive),
    waitForLock: (fd, offset, length, exclusive, req, done) => later(req, done, locks.lock(fd, offset, length, exclusive)),
    waitForLockSync: (fd, offset, length, exclusive) => locks.tryLock(fd, offset, length, exclusive, true),
    tryDowngradeLock: (fd, offset, length) => locks.tryLock(fd, offset, length, false),
    waitForDowngradeLock: (fd, offset, length, req, done) => later(req, done, locks.lock(fd, offset, length, false)),
    waitForDowngradeLockSync: (fd, offset, length) => locks.tryLock(fd, offset, length, false),
    tryUpgradeLock: (fd, offset, length) => locks.tryLock(fd, offset, length, true),
    waitForUpgradeLock: (fd, offset, length, req, done) => later(req, done, locks.lock(fd, offset, length, true)),
    waitForUpgradeLockSync: (fd, offset, length) => locks.tryLock(fd, offset, length, true, true),
    unlock: (fd, offset, length) => locks.unlock(fd, offset, length),

    trim: (fd, offset, length, req, done) => onFile(req, done, fd, 'trim', offset, length),
    sparse: (fd, req, done) => onFile(req, done, fd, 'sparse'),
    swap: (from, to, req, done) => later(req, done, ask('swap', files.resolve(from), files.resolve(to))),
    getAttr: (fd, name, req, done) => onFile(req, done, fd, 'getAttr', name),
    setAttr (fd, name, buffer, offset, length, req, done) {
      // `device-file` dates a folder's stamp, sets this attribute and only then writes the stamp, and refuses a stamp written 5 s after its date.
      // While the program is starting the answer could take that long, so the attribute is refused at once, which leaves it out of the stamp.
      if (!channel.ready && DEVICE_ATTRIBUTE.test(name)) {
        channel.tell('fsext', 'start')
        return later(req, done, Promise.reject(Object.assign(new Error('orivon-bare-wasm: attributes are not available while the storage program starts'), { code: 'ENOTSUP' })))
      }
      return onFile(req, done, fd, 'setAttr', name, new Uint8Array(buffer, offset, length))
    },
    removeAttr: (fd, name, req, done) => onFile(req, done, fd, 'removeAttr', name),
    listAttrs: (fd, req, done) => onFile(req, done, fd, 'listAttrs'),

    trimSync: unsupported('fsx.trimSync'),
    sparseSync: unsupported('fsx.sparseSync'),
    swapSync: unsupported('fsx.swapSync'),
    getAttrSync: unsupported('fsx.getAttrSync'),
    setAttrSync: unsupported('fsx.setAttrSync'),
    removeAttrSync: unsupported('fsx.removeAttrSync'),
    listAttrsSync: unsupported('fsx.listAttrsSync')
  }
}

module.exports = { bindingOf }
