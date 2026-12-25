// A PerformanceObserver on `gc` hears of each collection: kind 1 looked through everything, kind 2 at what is young.
// While 300,000 records are alive, sessions come and go, each a cycle: what they leave is collected without looking through the records.
const EventEmitter = require('bare-events')
const { PerformanceObserver } = require('bare-performance')

const records = []
for (let i = 0; i < 300000; i++) records.push({ id: i, name: `record ${i}`, at: { x: i }, tags: [i] })

const seen = { 1: 0, 2: 0 }
let odd = 0
const observer = new PerformanceObserver((list) => {
  for (const { name, entryType, startTime, duration, detail } of list.getEntries()) {
    seen[detail.kind]++
    if (name !== 'gc' || entryType !== 'gc' || !(startTime > 0) || !(duration > 0)) odd++
  }
})
observer.observe({ type: 'gc' })

function session () {
  const near = new EventEmitter()
  const far = new EventEmitter()
  near.far = far
  far.near = near
  near.chunks = Array.from({ length: 20 }, (_, i) => ({ near, i, data: new Uint8Array(64) }))
  near.on('data', (data) => far.emit('ack', data))
  far.on('ack', () => { far.acks = (far.acks || 0) + 1 })
  return near
}

let live = []
let turns = 0
setTimeout(function turn () {
  for (let i = 0; i < 40; i++) { const near = session(); near.emit('data', i); live.push(near) }
  live = live.slice(-400)
  if (++turns < 400) return setTimeout(turn, 0)
  setTimeout(() => {
    observer.disconnect()
    console.log('entries', odd === 0 ? 'as they should be' : `${odd} odd`)
    // one of everything may have been due when they began
    console.log('young', seen[2] >= 20 ? 'many times' : seen[2], 'everything', seen[1] <= 1 ? 'once at most' : seen[1])
    const count = seen[2]
    for (let i = 0; i < 100000; i++) { const a = {}; a.a = a }
    setTimeout(() => console.log('after disconnect()', seen[2] - count, records.length), 20)
  }, 20)
}, 0)
