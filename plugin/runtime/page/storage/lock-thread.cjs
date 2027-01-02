// The thread that holds the page's file locks as Web Locks. A thread of its own answers while the page waits in place: `fsx.tryLock` answers in
// the call, and a Web Lock is answered only later. A lock goes when its page does.
'use strict'

/** The thread's whole program. */
const source = `
const releases = new Map()
const listen = typeof require === 'function'
  ? (on) => require('node:worker_threads').parentPort.on('message', on)
  : (on) => { onmessage = ({ data }) => on(data) }
const say = typeof require === 'function' ? (message) => require('node:worker_threads').parentPort.postMessage(message) : (message) => postMessage(message)
listen(({ op, name, id, cell }) => {
  if (op === 'drop') {
    releases.get(name)?.()
    releases.delete(name)
    return
  }
  const answer = (ok) => {
    if (cell === undefined) return say({ id, ok })
    Atomics.store(cell, 0, ok ? 1 : 2)
    Atomics.notify(cell, 0)
  }
  navigator.locks.request(name, op === 'try' ? { ifAvailable: true } : {}, (lock) => {
    if (lock === null) return answer(false)
    return new Promise((release) => {
      releases.set(name, release)
      answer(true)
    })
  }).catch(() => { answer(false) })
})
`

/** How long the page waits for the thread to answer a call that cannot wait. */
const ANSWER_MS = 10_000

/**
 * @param {() => { post (message: object): void, listen (on: (message: any) => void): void, hold (on: boolean): void }} start
 */
function holderOver (start) {
  let thread
  let lastId = 0
  let answered
  const waiting = new Map()
  const running = () => {
    if (thread === undefined) {
      thread = start()
      thread.listen(({ id, ok }) => {
        waiting.get(id)?.(ok)
        waiting.delete(id)
        thread.hold(waiting.size > 0)
      })
      thread.hold(false)
    }
    return thread
  }
  const mustShare = () => {
    if (typeof SharedArrayBuffer !== 'function') {
      throw Object.assign(new Error('orivon-bare-wasm: a lock that answers in the call needs a cross-origin isolated page ("crossOriginIsolated": true in the manifest)'), { code: 'ENOTSUP' })
    }
  }
  return {
    /** Starts the thread ahead of the first lock: one that is not yet running cannot answer a page that waits. */
    start: running,
    /**
     * Resolves once the thread has answered, which a page that waits in place gives it no turn to start for: whoever is about to ask from
     * code that can wait awaits this first. Resolves after `ANSWER_MS` in any case, and the lock then says what is wrong.
     */
    ready () {
      return (answered ??= new Promise((resolve) => {
        const name = `orivon.bare-wasm.ready:${Math.random()}`
        const late = setTimeout(resolve, ANSWER_MS)
        this.take(name).then(() => {
          clearTimeout(late)
          this.drop(name)
          resolve()
        })
      }))
    },
    /** Whether the lock of `name` is the page's now, waiting in place for the answer. */
    tryNow (name, wait = false) {
      mustShare()
      const cell = new Int32Array(new SharedArrayBuffer(4))
      running().post({ op: wait ? 'wait' : 'try', name, cell })
      const end = performance.now() + ANSWER_MS
      while (Atomics.load(cell, 0) === 0) {
        if (performance.now() > end) throw Object.assign(new Error(`orivon-bare-wasm: no answer about the lock of ${name}`), { code: wait ? 'EDEADLK' : 'EIO' })
      }
      return Atomics.load(cell, 0) === 1
    },
    /** Resolves once the lock of `name` is the page's. */
    take (name) {
      const id = ++lastId
      return new Promise((resolve) => {
        waiting.set(id, resolve)
        running().post({ op: 'wait', name, id })
        thread.hold(true)
      })
    },
    drop (name) { running().post({ op: 'drop', name }) }
  }
}

module.exports = { source, holderOver }
