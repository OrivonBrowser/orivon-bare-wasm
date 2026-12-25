// Runs peer.js twice, one end writing to the other, as often as RUNS says, and prints each speed, then the middle one and the spread. LOSS drops that many of a
// hundred datagrams on their way, each way, in a relay between the two. See ../udx-speed.sh.
import { spawn } from 'node:child_process'
import { createSocket } from 'node:dgram'
import { once } from 'node:events'

const { ROOT, SHIM, BARE, BARE_NATIVE, APP } = process.env
const megabytes = Number(process.env.MB ?? 100)
const runs = Number(process.env.RUNS ?? 10)
const loss = Number(process.env.LOSS ?? 0)
const limit = Number(process.env.LIMIT ?? 20 + megabytes * (loss > 0 ? 6 : 2))
const kinds = { write: process.env.WRITER ?? 'wasm', read: process.env.READER ?? 'wasm' }

async function bound () {
  const socket = createSocket('udp4')
  socket.bind(0, '127.0.0.1')
  await once(socket, 'listening')
  return socket
}

/** Two ports nobody has now. */
async function freePorts () {
  const sockets = [await bound(), await bound()]
  const ports = sockets.map((socket) => socket.address().port)
  await Promise.all(sockets.map((socket) => new Promise((resolve) => socket.close(resolve))))
  return ports
}

/** What each end takes for the other: a socket that passes on what it hears, but for what is lost. The same ones are lost in every run. */
async function relay (writer, reader) {
  const [toWriter, toReader] = [await bound(), await bound()]
  let seed = 1
  let dropped = 0
  const lost = () => {
    seed = Math.imul(seed, 48271) % 0x7fffffff
    if (Math.abs(seed) % 100 >= loss) return false
    dropped++
    return true
  }
  for (const socket of [toWriter, toReader]) { socket.setRecvBufferSize(1 << 20); socket.setSendBufferSize(1 << 20) }
  toReader.on('message', (data) => { if (!lost()) toWriter.send(data, writer, '127.0.0.1') })
  toWriter.on('message', (data) => { if (!lost()) toReader.send(data, reader, '127.0.0.1') })
  return { writer: toReader.address().port, reader: toWriter.address().port, close: () => { toWriter.close(); toReader.close(); return dropped } }
}

function peer (role, own, other) {
  const args = [role, own, other, megabytes * 1e6].map(String)
  const child = kinds[role] === 'native'
    ? spawn(BARE_NATIVE, [`${APP}/peer.js`, ...args])
    : spawn(process.execPath, ['--experimental-wasm-exnref', ...(process.env[`NODE_FLAGS_${role}`] ?? '').split(' ').filter(Boolean), `${SHIM}/scripts/wasix-run.mjs`, '--dir', APP, BARE, '/peer.js', ...args], { env: { ...process.env, ORIVON_WASIX_COUNT: '1' } })
  const said = { out: '', err: '', calls: undefined }
  child.stdout.on('data', (text) => { said.out += text; child.emit('said') })
  child.stderr.on('data', (text) => { said.err += text })
  child.stdin.on('error', () => {})
  return { child, said, ended: once(child, 'close').then(([code]) => code) }
}

/** The kernel's round trips a run of this kind made, where the host counts them. */
function trips ({ err }) {
  const line = err.split('\n').find((text) => text.startsWith('calls: '))
  return line === undefined ? undefined : JSON.parse(line.slice(7))
}

async function once_ () {
  const [writer, reader] = await freePorts()
  const between = loss > 0 ? await relay(writer, reader) : { writer, reader, close: () => 0 }
  const read = peer('read', reader, between.writer)
  const stop = setTimeout(() => { read.child.kill(); write?.child.kill() }, limit * 1000)
  let write
  const failed = (why) => { clearTimeout(stop); read.child.kill(); write?.child.kill(); throw new Error(`${why}\n${read.said.err}${write?.said.err ?? ''}`) }
  while (!read.said.out.includes('ready')) if (await Promise.race([once(read.child, 'said'), read.ended.then(() => 'ended')]) === 'ended') failed('the reader ended early')
  write = peer('write', writer, between.reader)
  const codes = await Promise.all([read.ended, write.ended])
  clearTimeout(stop)
  const dropped = between.close()
  const [, bytes, ms] = /^read (\d+) ([\d.]+)$/m.exec(read.said.out) ?? failed(`status ${codes}`)
  if (codes.some((code) => code !== 0) || Number(bytes) !== megabytes * 1e6) failed(`status ${codes}, ${bytes} bytes`)
  return { speed: megabytes / (ms / 1000), dropped, calls: { write: trips(write.said), read: trips(read.said) } }
}

const middle = (list) => { const sorted = [...list].sort((a, b) => a - b); return (sorted[(sorted.length - 1) >> 1] + sorted[sorted.length >> 1]) / 2 }
const results = []
try {
  for (let i = 0; i < runs; i++) {
    const result = await once_()
    results.push(result)
    const made = Object.entries(result.calls).filter(([, calls]) => calls !== undefined)
      .map(([role, calls]) => `${role} ${Math.round(Object.values(calls).reduce((sum, n) => sum + n, 0) / megabytes)}`)
    console.log(`${result.speed.toFixed(1)} MB/s${made.length > 0 ? `, round trips a megabyte: ${made.join(', ')}` : ''}${loss > 0 ? `, ${result.dropped} datagrams lost` : ''}`)
  }
} catch (error) {
  console.log(error.message)
  process.exit(1)
}
if (process.env.CALLS === '1') {
  for (const [role, calls] of Object.entries(results.at(-1).calls)) {
    if (calls !== undefined) console.log(`${role}: ${Object.entries(calls).sort((a, b) => b[1] - a[1]).slice(0, 8).map(([name, n]) => `${name} ${(n / megabytes).toFixed(1)}`).join(', ')} a megabyte`)
  }
}
const speeds = results.map(({ speed }) => speed)
console.log(`${kinds.write} to ${kinds.read}, ${megabytes} MB${loss > 0 ? `, ${loss}% lost` : ''}: middle ${middle(speeds).toFixed(1)} MB/s of ${runs}, ${Math.min(...speeds).toFixed(1)} to ${Math.max(...speeds).toFixed(1)}`)
