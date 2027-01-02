// A hidden tab's timers run once a second, and after a while once a minute; an Electron main process, whose code this is, has timers that are never held
// back. Keepalives and timeouts of a connection are such timers, and peers hang up on one that says nothing for a minute. A Worker's timers go on, so
// while the page is hidden one tells the page when its next timer is due. Each timer is the page's own all along, and whichever clock comes first runs it.
'use strict'

/** What the Worker runs: `page-clock.js` of the site. */
const source = `let timer
onmessage = ({ data }) => { clearTimeout(timer); timer = setTimeout(() => postMessage(0), data) }
`

const CLOCK = Symbol.for('orivon-bare-wasm.clock')

/**
 * Puts the clock behind the timers of `scope`, the page's global object. Once: a second call does nothing.
 * @param {any} scope
 * @param {string} address where the site has the Worker's file
 */
function keepTime (scope, address) {
  const { document, setTimeout, setInterval, clearTimeout, performance, Worker } = scope
  if (document === undefined || Worker === undefined || setTimeout[CLOCK] === true) return

  /** By what `setTimeout` answered, each timer that is to run: when, and every how many milliseconds where it repeats. */
  const waiting = new Map()
  let worker
  let asked = Infinity

  const ask = (due) => {
    if (worker === undefined || due >= asked) return
    asked = due
    worker.postMessage(Math.max(0, due - performance.now()))
  }

  const tick = () => {
    asked = Infinity
    const now = performance.now()
    // Those a callback adds wait for the next turn.
    for (const [handle, one] of [...waiting]) {
      if (one.due > now || waiting.get(handle) !== one) continue
      // One that throws is the page's own uncaught error, and stops no other.
      try { one.run() } catch (error) { scope.queueMicrotask(() => { throw error }) }
    }
    next()
  }

  const next = () => {
    let first = Infinity
    for (const { due } of waiting.values()) if (due < first) first = due
    if (first < Infinity) ask(first)
  }

  const look = () => {
    if (document.visibilityState !== 'hidden') {
      worker?.terminate()
      worker = undefined
      asked = Infinity
      return
    }
    if (worker !== undefined) return
    try {
      worker = new Worker(address)
      worker.onmessage = tick
      worker.onerror = (event) => { event.preventDefault?.(); console.warn(`orivon-bare-wasm: ${address} does not run, so this tab's connections may end while it is hidden`) }
    } catch (error) {
      console.warn(`orivon-bare-wasm: no Worker, so this tab's connections may end while it is hidden: ${error.message}`)
      return
    }
    next()
  }

  /** `made` with the name and the members of `first`, which `util.promisify` reads. */
  const as = (first, made) => {
    for (const [key, member] of Object.entries(Object.getOwnPropertyDescriptors(first))) if (key !== 'prototype') Object.defineProperty(made, key, member)
    for (const key of Object.getOwnPropertySymbols(first)) Object.defineProperty(made, key, Object.getOwnPropertyDescriptor(first, key))
    return made
  }

  const own = (start, repeats) => as(start, function (callback, delay, ...args) {
    // What is no function is refused as it always was.
    if (typeof callback !== 'function') return start.call(scope, callback, delay, ...args)
    const ms = Math.max(1, Number(delay) || 0)
    const one = { due: performance.now() + ms, run }
    let handle
    function run () {
      if (repeats) one.due = performance.now() + ms
      else waiting.delete(handle)
      callback.apply(handle, args)
    }
    handle = start.call(scope, () => {
      // The other clock ran it meanwhile, and its next turn has not come.
      if (waiting.get(handle) !== one || (repeats && performance.now() < one.due - ms / 2)) return
      run()
    }, delay)
    waiting.set(handle, one)
    if (typeof handle === 'object') follow(handle, one, ms)
    ask(one.due)
    return handle
  })

  /** Node's timer has members that start it again and end it. */
  function follow (handle, one, ms) {
    let ended = false
    for (const key of ['refresh', 'close', Symbol.dispose]) {
      const member = key === undefined ? undefined : handle[key]
      if (typeof member !== 'function') continue
      handle[key] = function () {
        if (key !== 'refresh') ended = true
        if (ended) waiting.delete(handle)
        else {
          one.due = performance.now() + ms
          waiting.set(handle, one)
          ask(one.due)
        }
        return member.call(this)
      }
    }
    one.end = () => { ended = true }
  }

  const clear = (stop) => as(stop, function (handle) {
    // A timer may be named by its number too.
    const named = handle !== undefined && handle !== null && typeof handle !== 'object' ? [...waiting.keys()].filter((one) => +one === +handle) : [handle]
    for (const one of named) {
      waiting.get(one)?.end?.()
      waiting.delete(one)
    }
    return stop.call(scope, handle)
  })

  const made = { setTimeout: own(setTimeout, false), setInterval: own(setInterval, true), clearTimeout: clear(clearTimeout), clearInterval: clear(scope.clearInterval) }
  made.setTimeout[CLOCK] = true
  Object.assign(scope, made)
  document.addEventListener('visibilitychange', look)
  look()
}

module.exports = { keepTime, source }
