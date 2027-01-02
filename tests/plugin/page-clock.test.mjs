// The clock of a hidden tab (runtime/page/clock.cjs), over a page whose own timers are held back for as long as it is hidden, as a browser's are.
import assert from 'node:assert/strict'
import { createRequire } from 'node:module'
import { test } from 'node:test'
import { setTimeout as sleep } from 'node:timers/promises'

const require = createRequire(import.meta.url)
const { keepTime, source } = require('../../plugin/runtime/page/clock.cjs')

/** A page with Node's timers, each of which waits for the page to be seen; and a Worker that runs the clock's own source. */
function page (hidden) {
  const started = new Set()
  let look
  const document = { visibilityState: hidden ? 'hidden' : 'visible', addEventListener: (_name, heard) => { look = heard } }
  const seen = []
  const held = (start) => (run, ms) => start(() => { if (document.visibilityState === 'hidden') seen.push(run); else run() }, ms)
  class Worker {
    constructor (address) {
      this.address = address
      started.add(this)
      const scope = {}
      new Function('scope', 'postMessage', `with (scope) { ${source.replace('onmessage =', 'scope.onmessage =')} }`)(scope, () => { if (started.has(this)) this.onmessage() })
      this.postMessage = (data) => scope.onmessage({ data })
    }

    terminate () { started.delete(this) }
  }
  const scope = { document, performance, Worker, queueMicrotask, setTimeout: held(setTimeout), setInterval: held(setInterval), clearTimeout, clearInterval }
  keepTime(scope, '/x/page-clock.js')
  return { scope, started, show (on) { document.visibilityState = on ? 'visible' : 'hidden'; look(); for (const run of seen.splice(0)) if (on) run() } }
}

test('a seen page has its own timers and no Worker', async () => {
  const { scope, started } = page(false)
  let ran = 0
  scope.setTimeout((by) => { ran += by }, 5, 2)
  await sleep(30)
  assert.equal(ran, 2)
  assert.equal(started.size, 0)
})

test('a hidden page\'s timers run when they are due, once each, and the page\'s own then find nothing to do', async () => {
  const { scope, started, show } = page(false)
  const ran = []
  scope.setTimeout(() => ran.push('before'), 20)
  show(false)
  assert.equal(started.size, 1)
  scope.setTimeout(() => ran.push('second'), 15)
  scope.setTimeout(() => ran.push('first'), 5)
  await sleep(80)
  assert.deepEqual(ran, ['first', 'second', 'before'])
  show(true)
  assert.equal(started.size, 0)
  assert.equal(ran.length, 3)
})

test('an interval goes on while hidden, and stops when it is cleared', async () => {
  const { scope } = page(true)
  let ran = 0
  const handle = scope.setInterval(() => { ran++ }, 10)
  await sleep(120)
  assert.ok(ran >= 5 && ran <= 13, String(ran))
  scope.clearInterval(handle)
  const then = ran
  await sleep(50)
  assert.equal(ran, then)
})

test('a timer that is cleared, closed or named by its number never runs, and one that is refreshed runs later', async () => {
  const { scope } = page(true)
  const ran = []
  scope.clearTimeout(scope.setTimeout(() => ran.push('cleared'), 10))
  scope.clearTimeout(+scope.setTimeout(() => ran.push('by number'), 10))
  const closed = scope.setTimeout(() => ran.push('closed'), 10)
  closed.close()
  closed.refresh()
  const later = scope.setTimeout(() => ran.push('later'), 40)
  await sleep(25)
  later.refresh()
  await sleep(25)
  assert.deepEqual(ran, [])
  await sleep(40)
  assert.deepEqual(ran, ['later'])
  later.refresh()
  await sleep(60)
  assert.deepEqual(ran, ['later', 'later'])
})

test('a callback that throws is the page\'s uncaught error and stops no other', async () => {
  const { scope } = page(true)
  const thrown = []
  scope.queueMicrotask = (run) => { try { run() } catch (error) { thrown.push(error.message) } }
  let ran = false
  scope.setTimeout(() => { throw new Error('mine') }, 5)
  scope.setTimeout(() => { ran = true }, 5)
  await sleep(40)
  assert.deepEqual(thrown, ['mine'])
  assert.ok(ran)
})
