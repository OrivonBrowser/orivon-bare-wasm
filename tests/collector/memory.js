// Memory comes back while a script runs: each of these goes through more than it may keep, and the last two through more than there is.
const EventEmitter = require('bare-events')
const os = require('bare-os')
const MB = 1024 * 1024
const held = () => Math.round(os.memoryUsage().rss / MB)

function measure (name, limit, run) {
  const before = held()
  const start = Date.now()
  run()
  const more = held() - before
  console.log(more <= limit ? 'ok' : 'WRONG', `${name}: ${more} MB more, may be ${limit}; ${Date.now() - start} ms`)
}

measure('1,000,000 pairs of small objects', 60, () => {
  for (let i = 0; i < 1000000; i++) {
    const a = {}
    const b = { a }
    a.b = b
  }
})

measure('40,000 emitters whose handlers close over them, with 4 KB each', 100, () => {
  for (let i = 0; i < 40000; i++) {
    const emitter = new EventEmitter()
    const buffer = Buffer.alloc(4096)
    emitter.on('data', () => emitter.emit('end', buffer))
    emitter.on('end', () => emitter.removeAllListeners())
  }
})

const map = new WeakMap()
measure('3 GB of values in a WeakMap, under keys that nobody has', 200, () => {
  for (let i = 0; i < 3000; i++) map.set({ i }, Buffer.alloc(MB))
})

measure('5 GB of buffers, each in a cycle', 200, () => {
  for (let i = 0; i < 2500; i++) {
    const stream = { buffer: Buffer.alloc(2 * MB) }
    stream.read = () => stream.buffer
  }
})
