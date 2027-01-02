// stream-speed.cjs <folder of hyperdht> [MB]: one HyperDHT connection to a peer in a process of its own, which is always native, that many megabytes each
// way: how long, and the processor time this side took. PAGE=1 puts this side over the add-ons of page/build.sh.
'use strict'
const { fork } = require('node:child_process')
const [, , folder, megabytes = '50', role] = process.argv
const DHT = require(folder)
const bytes = Number(megabytes) * 1024 * 1024
const chunk = Buffer.alloc(64 * 1024, 7)

const send = (stream) => new Promise((resolve, reject) => {
  let left = bytes
  const more = () => { while (left > 0) { left -= chunk.length; if (!stream.write(chunk)) return } }
  stream.on('drain', more)
  stream.on('error', reject)
  more()
  resolve()
})
const receive = (stream) => new Promise((resolve) => {
  let got = 0
  stream.on('data', function take (data) {
    got += data.length
    if (got >= bytes) { stream.off('data', take); resolve() }
  })
})

async function peer () {
  const createTestnet = require(`${folder}/testnet`)
  const testnet = await createTestnet(4)
  const server = testnet.nodes[3].createServer()
  server.on('connection', async (stream) => {
    stream.on('error', () => {})
    await receive(stream)
    process.send('received')
    process.once('message', () => send(stream))
  })
  await server.listen()
  process.send({ bootstrap: testnet.bootstrap, key: server.publicKey.toString('hex') })
}

async function main () {
  const { PAGE, LATER, ...env } = process.env
  const other = fork(__filename, [folder, megabytes, 'peer'], { env, execArgv: [] })
  const heard = () => new Promise((resolve) => other.once('message', resolve))
  const { bootstrap, key } = await heard()
  const node = new DHT({ bootstrap })
  const started = performance.now()
  const stream = node.connect(Buffer.from(key, 'hex'))
  stream.on('error', (error) => { console.error(error); process.exit(1) })
  await new Promise((resolve) => stream.once('open', resolve))
  console.log(`connected in ${(performance.now() - started).toFixed(0)} ms`)
  const measure = async (what, run) => {
    const cpu = process.cpuUsage()
    const from = performance.now()
    await run()
    const ms = performance.now() - from
    const used = process.cpuUsage(cpu)
    console.log(`${what} ${megabytes} MB in ${ms.toFixed(0)} ms, ${(Number(megabytes) * 1000 / ms).toFixed(1)} MB/s, ${((used.user + used.system) / 1000).toFixed(0)} ms of processor`)
  }
  await measure('sent    ', async () => { const done = heard(); await send(stream); await done })
  await measure('received', async () => { const done = receive(stream); other.send('go'); await done })
  other.kill()
  process.exit(0)
}

if (role === 'peer') peer()
else main()
