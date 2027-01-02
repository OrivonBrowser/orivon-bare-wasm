// The page's end of the program that holds the storage add-ons (page/storage/helper.js): what is called and who hears the answer. The program is
// started at the first call, once for the page.
'use strict'

const { encode, decoderOf } = require('./wire.cjs')

/**
 * @param {() => { write (bytes: Uint8Array): void, listen (data: (chunk: Uint8Array) => void, ended: (why: Error) => void): void, hold (on: boolean): void }} start
 * starts the program and answers its IPC connection. `hold` says whether the page's process has to wait for it.
 */
function channelTo (start) {
  let connection
  let broken
  let lastReply = 0
  let ready = false
  const waiting = new Map()
  let queue = []
  let queued = 0

  const held = () => { connection?.hold(waiting.size > 0 || queue.length > 0) }

  function fail (why) {
    if (broken !== undefined) return
    broken = why
    const answers = [...waiting.values()]
    waiting.clear()
    queue = []
    for (const answer of answers) queueMicrotask(() => { answer.failed(why) })
    held()
  }

  function flush () {
    if (queue.length === 0) return
    const size = queue.reduce((sum, one) => sum + one.length, 0)
    const out = queue.length === 1 ? queue[0] : new Uint8Array(size)
    if (queue.length > 1) {
      let at = 0
      for (const one of queue) {
        out.set(one, at)
        at += one.length
      }
    }
    queue = []
    queued = 0
    connection.write(out)
    held()
  }

  function received ([reply, ...answer]) {
    if (reply === 0) {
      // 'ready', or a call that has no callback and failed.
      if (answer[0] === 'ready') ready = true
      else console.error(`orivon-bare-wasm: ${answer[0]}: ${answer[1]?.message ?? answer[1]}`)
      return
    }
    const one = waiting.get(reply)
    if (one === undefined) return
    waiting.delete(reply)
    held()
    one.done(...answer)
  }

  function open () {
    connection = start()
    connection.listen(decoderOf(received), fail)
  }

  function send (reply, module, name, args) {
    try {
      if (connection === undefined && broken === undefined) open()
    } catch (error) {
      fail(error)
    }
    if (broken !== undefined) return
    const bytes = encode([reply, module, name, ...args])
    if (queue.length === 0) queueMicrotask(flush)
    queue.push(bytes)
    queued += bytes.length
    if (queued > 1 << 20) flush()
  }

  return {
    /** Whether the program has said it is up. */
    get ready () { return ready },
    /** A call nothing is heard of. */
    tell (module, name, ...args) { send(0, module, name, args) },
    /** Registers who hears one answer and gives the number to send: `failed` hears that the program is gone. */
    expect (done, failed = done) {
      const reply = ++lastReply
      if (broken !== undefined) queueMicrotask(() => { failed(broken) })
      else waiting.set(reply, { done, failed })
      return reply
    },
    forget (reply) {
      waiting.delete(reply)
      held()
    },
    ask (reply, module, name, ...args) { send(reply, module, name, args) }
  }
}

module.exports = { channelTo }
