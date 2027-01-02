// Which file each descriptor of the page's `fs` is, and when it is closed: a lock is on a file and ends with its descriptor. Node says
// neither, so the calls that open and close are watched, from the moment a storage package is loaded.
'use strict'

function watchFiles (fs, path) {
  const paths = new Map()
  const closers = new Map()

  const opened = (fd, file) => { paths.set(fd, path.resolve(String(file?.pathname ?? file))) }
  const closed = (fd) => {
    paths.delete(fd)
    const on = closers.get(fd)
    closers.delete(fd)
    for (const one of on ?? []) one()
  }

  const { open, openSync, close, closeSync, promises } = fs
  fs.open = function (file, ...rest) {
    const done = rest.pop()
    return open.call(this, file, ...rest, (error, fd) => {
      if (!error) opened(fd, file)
      done(error, fd)
    })
  }
  fs.openSync = function (file, ...rest) {
    const fd = openSync.call(this, file, ...rest)
    opened(fd, file)
    return fd
  }
  fs.close = function (fd, done) {
    closed(fd)
    return done === undefined ? close.call(this, fd) : close.call(this, fd, done)
  }
  fs.closeSync = function (fd) {
    closed(fd)
    return closeSync.call(this, fd)
  }
  const openHandle = promises.open
  promises.open = async function (file, ...rest) {
    const handle = await openHandle.call(this, file, ...rest)
    const fd = handle.fd
    opened(fd, file)
    const closeHandle = handle.close.bind(handle)
    handle.close = () => {
      closed(fd)
      return closeHandle()
    }
    return handle
  }

  return {
    pathOf (fd) {
      const found = paths.get(fd)
      if (found === undefined) throw Object.assign(new Error(`orivon-bare-wasm: no file is known as descriptor ${fd}`), { code: 'EBADF' })
      return found
    },
    resolve: (file) => path.resolve(file),
    onClose (fd, done) {
      if (!closers.has(fd)) closers.set(fd, [])
      closers.get(fd).push(done)
    },
    close (fd) { return new Promise((resolve) => { fs.close(fd, () => resolve()) }) }
  }
}

/**
 * The same over the shim's own table of open files, in a page: a bundle's `fs` cannot be written over. Its entries follow a rename.
 * @param {Map<number, { path: string }>} open the shim's `fs/open-files.js`
 */
function shimFiles (open, fs, path) {
  const closers = new Map()
  const forget = open.delete.bind(open)
  open.delete = (fd) => {
    const on = closers.get(fd)
    closers.delete(fd)
    const was = forget(fd)
    for (const one of on ?? []) one()
    return was
  }
  return {
    pathOf (fd) {
      const found = open.get(fd)
      if (found === undefined) throw Object.assign(new Error(`orivon-bare-wasm: no file is open as descriptor ${fd}`), { code: 'EBADF' })
      return path.resolve(found.path)
    },
    resolve: (file) => path.resolve(file),
    onClose (fd, done) {
      if (!closers.has(fd)) closers.set(fd, [])
      closers.get(fd).push(done)
    },
    close (fd) { return new Promise((resolve) => { fs.close(fd, () => resolve()) }) }
  }
}

module.exports = { watchFiles, shimFiles }
