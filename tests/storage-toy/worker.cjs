// The same folder in a Bare worker, with the add-ons as bare.wasm holds them. It says what it found over its IPC and ends.
const Corestore = require('corestore')
const Hyperbee = require('hyperbee')

const [dir, mode] = Bare.argv.slice(2)
const say = (line) => Bare.IPC.write(`${line}\n`)

const timed = async (what, work) => {
  const from = Date.now()
  await work()
  say(`${what}: ${Date.now() - from} ms`)
}

/** The page's `bench`, in the worker. */
async function bench () {
  let store, core
  await timed('open', async () => {
    store = new Corestore(dir)
    await store.ready()
    core = store.get({ name: 'log' })
    await core.ready()
  })
  await timed('1000 appends one at a time', async () => { for (let i = 0; i < 1000; i++) await core.append(`block ${i}`) })
  await timed('10000 appends in blocks of 100', async () => { for (let i = 0; i < 100; i++) await core.append(Array.from({ length: 100 }, (_, j) => `block ${i} ${j}`)) })
  await timed('11000 gets', async () => { for (let i = 0; i < 11000; i++) await core.get(i) })
  await store.close()
}

async function main () {
  if (mode === 'bench') return bench()
  if (mode === 'start') return say('up')
  const store = new Corestore(dir)
  await store.ready()
  // `hold` keeps the folder open until the page has tried it.
  if (mode === 'hold') {
    say('held')
    await new Promise((resolve) => setTimeout(resolve, 5000))
    return store.close()
  }
  const core = store.get({ name: 'log' })
  await core.ready()
  const bee = new Hyperbee(store.get({ name: 'bee' }), { keyEncoding: 'utf-8', valueEncoding: 'utf-8' })
  await bee.ready()
  say(`key ${core.key.toString('hex')}`)
  say(`length ${core.length} last ${(await core.get(core.length - 1)).toString()}`)
  say(`bee page ${(await bee.get('page'))?.value}`)
  if (mode === 'write') {
    await core.append('from the worker')
    await bee.put('worker', 'value of the worker')
  }
  await store.close()
}

main().catch((error) => say(`refused: ${error.message}`)).then(() => Bare.IPC.end())
