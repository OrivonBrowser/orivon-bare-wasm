// The same work on a database and on a log: natively, over the page's stand-ins (PAGE=1) and in a worker (storage-bench.sh).
'use strict'
const RocksDB = require('rocksdb-native')
const Hypercore = require('hypercore')

const N = 10000
const now = () => Date.now()
const out = []

async function timed (what, work) {
  const from = now()
  await work()
  out.push(`${what} ${now() - from} ms`)
}

async function main (dir) {
  const db = new RocksDB(`${dir}/db`)
  await timed('start+open', () => db.ready())
  await timed('open another', async () => {
    const other = new RocksDB(`${dir}/other`)
    await other.ready()
    await other.close()
  })
  const key = (i) => `key ${String(i).padStart(6, '0')}`
  await timed(`${N} writes in batches of 64`, async () => {
    for (let i = 0; i < N; i += 64) {
      const batch = db.write()
      for (let j = i; j < Math.min(N, i + 64); j++) batch.tryPut(key(j), `value ${j}`)
      await batch.flush()
      batch.destroy()
    }
  })
  await timed(`${N} reads in batches of 64`, async () => {
    for (let i = 0; i < N; i += 64) {
      const batch = db.read()
      const values = []
      for (let j = i; j < Math.min(N, i + 64); j++) values.push(batch.get(key(j)))
      batch.tryFlush()
      await Promise.all(values)
      batch.destroy()
    }
  })
  await timed('1000 reads one at a time', async () => { for (let i = 0; i < 1000; i++) await db.get(key(i)) })
  await timed(`a range of ${N}`, async () => {
    let seen = 0
    for await (const entry of db.iterator({ gte: 'key', lt: 'kez' })) seen += entry.value.length > 0 ? 1 : 0
    if (seen !== N) throw new Error(`saw ${seen}`)
  })
  await db.close()
  const core = new Hypercore(`${dir}/core`)
  await timed('hypercore open', () => core.ready())
  await timed('1000 appends one at a time', async () => { for (let i = 0; i < 1000; i++) await core.append(`block ${i}`) })
  await timed(`${N} appends in blocks of 100`, async () => {
    for (let i = 0; i < N; i += 100) await core.append(Array.from({ length: 100 }, (_, j) => `block ${i + j}`))
  })
  await timed(`${core.length} gets`, async () => { for (let i = 0; i < core.length; i++) await core.get(i) })
  await core.close()
  console.log(out.join('\n'))
}

main(typeof Bare === 'undefined' ? process.argv[2] : Bare.argv[2]).catch((error) => {
  console.log(out.join('\n'))
  console.log(error.stack)
  ;(typeof Bare === 'undefined' ? process : Bare).exit(1)
})
