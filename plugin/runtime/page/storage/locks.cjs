// The page's locks on its files, kept as Linux keeps those of open file descriptions, with one Web Lock for each file while any is held. Its
// name is the one the host takes for a program's locks, so a worker, another tab and this page keep each other out of a file.
'use strict'

const ROOT = '/orivon/app/'
/** The name of a file's Web Lock: the host names it by the file's path in the site's files. */
const lockName = (file) => `orivon.wasix.lock:${file.startsWith(ROOT) ? file.slice(ROOT.length) : file.slice(1)}`

const again = () => Object.assign(new Error('resource temporarily unavailable'), { code: 'EAGAIN' })

/**
 * @param {ReturnType<import('./lock-thread.cjs').holderOver>} holder
 * @param {ReturnType<import('./files.cjs').watchFiles>} files
 */
function locksOver (holder, files) {
  /** By Web Lock name: the ranges held, whether the Web Lock is the page's, and who waits for a change. */
  const byName = new Map()
  /** The names each descriptor has a range in. */
  const byFd = new Map()

  const record = (name) => {
    let found = byName.get(name)
    if (found === undefined) byName.set(name, found = { ranges: [], held: false, taking: undefined, waiting: [] })
    return found
  }

  const changed = (name) => {
    const one = record(name)
    const waiting = one.waiting.splice(0)
    if (one.ranges.length === 0 && waiting.length === 0 && one.taking === undefined) {
      if (one.held) holder.drop(name)
      byName.delete(name)
    }
    for (const wake of waiting) wake()
  }

  const rangeOf = (offset, length) => [offset, length === 0 ? Infinity : offset + length]

  const conflicts = (one, fd, [start, end], exclusive) =>
    one.ranges.some((range) => range.fd !== fd && range.start < end && start < range.end && (range.exclusive || exclusive))

  /** Takes what `fd` holds of the range away, keeping what of its ranges lies outside it. */
  function cut (one, fd, [start, end]) {
    const kept = []
    for (const range of one.ranges) {
      if (range.fd !== fd || range.end <= start || range.start >= end) { kept.push(range); continue }
      if (range.start < start) kept.push({ ...range, end: start })
      if (range.end > end) kept.push({ ...range, start: end })
    }
    one.ranges = kept
  }

  function put (name, fd, range, exclusive) {
    const one = record(name)
    cut(one, fd, range)
    one.ranges.push({ fd, start: range[0], end: range[1], exclusive })
    if (!byFd.has(fd)) {
      byFd.set(fd, new Set())
      files.onClose(fd, () => { release(fd) })
    }
    byFd.get(fd).add(name)
  }

  function release (fd) {
    const names = byFd.get(fd) ?? []
    byFd.delete(fd)
    for (const name of names) {
      cut(record(name), fd, [0, Infinity])
      changed(name)
    }
  }

  /**
   * Locks in the call, or throws EAGAIN. With `wait` it waits in place for another program; a lock this page itself holds could only be let go
   * by the thread that waits, which is EDEADLK.
   */
  function tryLock (fd, offset, length, exclusive, wait = false) {
    const name = lockName(files.pathOf(fd))
    const one = record(name)
    const range = rangeOf(offset, length)
    const refused = () => {
      changed(name)
      if (!wait) throw again()
      throw Object.assign(new Error('resource deadlock avoided'), { code: 'EDEADLK' })
    }
    if (conflicts(one, fd, range, exclusive)) refused()
    if (!one.held) {
      if (one.taking !== undefined || !holder.tryNow(name, wait)) refused()
      one.held = true
    }
    put(name, fd, range, exclusive)
  }

  async function lock (fd, offset, length, exclusive) {
    const name = lockName(files.pathOf(fd))
    const range = rangeOf(offset, length)
    for (;;) {
      const one = record(name)
      if (conflicts(one, fd, range, exclusive)) {
        await new Promise((resolve) => { one.waiting.push(resolve) })
        continue
      }
      if (one.held) break
      one.taking ??= holder.take(name).then(() => {
        one.held = true
        one.taking = undefined
      })
      await one.taking
    }
    put(name, fd, range, exclusive)
  }

  function unlock (fd, offset, length) {
    const name = lockName(files.pathOf(fd))
    cut(record(name), fd, rangeOf(offset, length))
    changed(name)
  }

  return { tryLock, lock, unlock, release, start: () => { holder.start() }, ready: () => holder.ready() }
}

module.exports = { locksOver, lockName }
