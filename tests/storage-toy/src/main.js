// Corestore and Hyperbee in the page's own code, with no worker. `?do=` picks what runs: write, read, second, bench. Each line of what happened is
// on the page and in `window.toy`.
import Sidecar from 'bare-sidecar'
import Corestore from 'corestore'
import Hyperbee from 'hyperbee'

const params = new URLSearchParams(location.search)
const toy = (window.toy = { lines: [], done: false, error: undefined })
const say = (line) => {
  toy.lines.push(line)
  document.getElementById('log').textContent += `${line}\n`
}
const timed = async (what, work) => {
  const from = performance.now()
  await work()
  say(`${what}: ${Math.round(performance.now() - from)} ms`)
}

async function open () {
  const store = new Corestore(params.get('dir') ?? 'store')
  await store.ready()
  const core = store.get({ name: 'log' })
  await core.ready()
  const bee = new Hyperbee(store.get({ name: 'bee' }), { keyEncoding: 'utf-8', valueEncoding: 'utf-8' })
  await bee.ready()
  return { store, core, bee }
}

const report = async ({ core, bee }) => {
  let keys = 0
  for await (const entry of bee.createReadStream()) keys += entry.value.startsWith('value') ? 1 : 0
  say(`key ${core.key.toString('hex')}`)
  say(`length ${core.length} keys ${keys}`)
  if (core.length > 0) say(`last ${(await core.get(core.length - 1)).toString()}`)
}

/** What the worker says of the folder, as lines. */
const inWorker = (mode, dir) => new Promise((resolve, reject) => {
  const worker = new Sidecar('worker.cjs', [`/orivon/app/${dir}`, mode])
  let said = ''
  worker.on('data', (data) => { said += data })
  worker.on('error', reject)
  worker.on('end', () => { resolve(said.trim().split('\n')) })
})

const runs = {
  /** A worker reads what the page wrote, is kept out while the page holds it, and the page reads what the worker added. */
  async worker () {
    const dir = params.get('dir') ?? 'store'
    let all = await open()
    await all.core.append('from the page')
    await all.bee.put('page', 'value of the page')
    say('page holds the folder')
    for (const line of await inWorker('second', dir)) say(`worker: ${line}`)
    await report(all)
    await all.store.close()
    for (const line of await inWorker('write', dir)) say(`worker: ${line}`)
    all = await open()
    say('page reads what the worker added')
    await report(all)
    await all.store.close()
  },
  async write () {
    let all
    await timed('open', async () => { all = await open() })
    await timed('100 appends', async () => { for (let i = 0; i < 100; i++) await all.core.append(`block ${all.core.length}`) })
    await timed('100 puts', async () => { for (let i = 0; i < 100; i++) await all.bee.put(`key ${i}`, `value ${i}`) })
    await report(all)
    // `keep` leaves it open: the page is then closed under it.
    if (!params.has('keep')) await all.store.close()
  },
  async read () {
    const all = await open()
    await report(all)
    if (!params.has('keep')) await all.store.close()
  },
  async second () {
    try {
      const all = await open()
      say('opened')
      await all.store.close()
    } catch (error) {
      say(`refused: ${error.code ?? ''} ${error.message}`)
    }
  },
  /** The worker holds the folder and the page is kept out; after the worker has ended, the page opens it. */
  async held () {
    const dir = params.get('dir') ?? 'held-by-worker'
    const worker = new Sidecar('worker.cjs', [`/orivon/app/${dir}`, 'hold'])
    const ended = new Promise((resolve, reject) => { worker.on('end', resolve); worker.on('error', reject) })
    await new Promise((resolve) => worker.on('data', (data) => { if (String(data).includes('held')) resolve() }))
    say('worker holds the folder')
    await runs.second()
    await ended
    await runs.second()
  },
  /** How long a worker takes from its start to its end when it only loads its modules, five times: the first also fetches the program. */
  async start () {
    for (let i = 1; i <= 5; i++) await timed(`worker ${i}, start to end`, () => inWorker('start', 'none'))
  },
  async workerbench () {
    await timed('worker start to end', async () => { for (const line of await inWorker('bench', params.get('dir'))) say(`worker: ${line}`) })
  },
  async bench () {
    let all
    await timed('start and open', async () => { all = await open() })
    await timed('1000 appends one at a time', async () => { for (let i = 0; i < 1000; i++) await all.core.append(`block ${i}`) })
    await timed('10000 appends in blocks of 100', async () => { for (let i = 0; i < 100; i++) await all.core.append(Array.from({ length: 100 }, (_, j) => `block ${i} ${j}`)) })
    await timed('11000 gets', async () => { for (let i = 0; i < 11000; i++) await all.core.get(i) })
    await all.store.close()
  }
}

runs[params.get('do') ?? 'write']().then(() => { toy.done = true }, (error) => {
  say(`error: ${error.stack}`)
  toy.error = String(error.stack ?? error)
  toy.done = true
})
