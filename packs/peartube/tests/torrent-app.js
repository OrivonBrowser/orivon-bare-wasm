// Run by Bare, native or bare.wasm: the engine of peartube-torrent-bare against the local swarm that torrent-host.mjs serves.
global.Buffer = require('bare-buffer')
const net = require('bare-net')
const fs = require('bare-fs')
const os = require('bare-os')
const path = require('bare-path')
const assert = require('bare-assert')
const { TorrentEngine, binding } = require('peartube-torrent-bare')

const config = JSON.parse(fs.readFileSync(path.join(path.dirname(Bare.argv[1]), 'config.json')))
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'torrent-'))
const engine = (name, more) => new TorrentEngine({ storageDir: path.join(tmp, name), dhtEnabled: false, lsdEnabled: false, ...more })
const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms))
const same = (bytes, from) => { for (let i = 0; i < bytes.byteLength; i++) if (bytes[i] !== config.data[from + i]) return false; return true }
const rejects = async (promise, code, what) => {
  try { await promise } catch (err) { return assert(err.code === code, `${what}: ${err.code} ${err.message}`) }
  assert(false, `${what}: resolved`)
}
const einval = (fn, what) => {
  try { fn() } catch (err) { return assert(err.code === 'EINVAL', `${what}: ${err.code}`) }
  assert(false, `${what}: no error`)
}

// One request of the engine's HTTP server, over a socket.
function get (url, range) {
  const [, host, port, at] = /^http:\/\/([^:/]+):(\d+)(\/.*)$/.exec(url)
  return new Promise((resolve, reject) => {
    const chunks = []
    const socket = net.createConnection({ host, port: Number(port) }, () => socket.write(`GET ${at} HTTP/1.1\r\nHost: ${host}\r\n${range ? `Range: ${range}\r\n` : ''}Connection: close\r\n\r\n`))
    socket.on('data', (chunk) => chunks.push(chunk))
    socket.on('error', reject)
    socket.on('close', () => {
      const all = Buffer.concat(chunks)
      const end = all.indexOf('\r\n\r\n')
      resolve({ status: Number(all.subarray(9, 12).toString()), body: all.subarray(end + 4) })
    })
  })
}

async function main () {
  config.data = Buffer.from(fs.readFileSync(path.join(path.dirname(Bare.argv[1]), 'film.bin')))

  // Two engines at once: each downloads from the swarm, one reads ranges, one streams over HTTP.
  const one = engine('one', { prewarmBytes: 0 })
  const two = engine('two')
  const [a, b] = await Promise.all([one.resolveMagnet(config.magnet, { fileIdx: 0 }), two.resolveMagnet(config.magnet, { fileIdx: 0 })])
  const read = await one.readRange(a.sessionId, 65536, 131071)
  assert(read.byteLength === 65536 && same(read, 65536), 'readRange')
  console.log('ok readRange')
  const part = await get(b.httpUrl, 'bytes=65536-131071')
  assert(part.status === 206 && part.body.byteLength === 65536 && same(part.body, 65536), `range over HTTP: ${part.status} ${part.body.byteLength}`)
  console.log('ok HTTP 206')
  const full = await get(b.httpUrl)
  assert(full.status === 200 && full.body.byteLength === config.data.byteLength && same(full.body, 0), `whole file: ${full.status} ${full.body.byteLength}`)
  console.log('ok HTTP 200, whole file')
  assert(one.status().activeTorrents >= 1, 'status')
  await one.releaseSession(a.sessionId)
  one.close()
  one.close()
  two.close()
  console.log('ok closed twice')

  // A close rejects what is in flight.
  const stalled = engine('stalled')
  const keep = setTimeout(() => {}, 5000)
  const pending = [stalled.resolveMagnet(config.stall, { timeoutMs: 25000 }), stalled.resolveMagnet(config.stall, { timeoutMs: 25000 })]
  await sleep(150)
  stalled.close()
  for (const each of pending) await rejects(each, 'BT_CLOSED', 'resolveMagnet')
  clearTimeout(keep)
  console.log('ok close rejects resolveMagnet')

  const reading = engine('reading', { prewarmBytes: 0 })
  const session = await reading.resolveMagnet(config.magnet, { fileIdx: 0 })
  await new Promise((resolve, reject) => { const s = net.createConnection({ host: '127.0.0.1', port: config.control }, () => s.write('close')); s.on('data', () => { s.end(); resolve() }); s.on('error', reject) })
  const range = reading.readRange(session.sessionId, config.data.byteLength - 65536, config.data.byteLength - 1)
  await sleep(100)
  reading.close()
  await rejects(range, 'BT_CLOSED', 'readRange')
  console.log('ok close rejects readRange')

  // A handle of another kind, and a destroyed one.
  const raw = binding.create(JSON.stringify({ storageDir: path.join(tmp, 'raw'), dhtEnabled: false, lsdEnabled: false }))
  const cancel = binding.createCancel()
  einval(() => binding.status(cancel), 'status(cancel)')
  einval(() => binding.destroy(cancel), 'destroy(cancel)')
  einval(() => binding.tripCancel(raw), 'tripCancel(engine)')
  einval(() => binding.readRange(raw, 's', 0, 10, raw), 'readRange(.., engine)')
  binding.destroy(raw)
  binding.destroy(raw)
  assert(binding.status(raw) === null && binding.httpPort(raw) === 0, 'after destroy')
  console.log('ok handles')

  // Ending the program with an engine still running and a request in flight.
  const left = engine('left')
  left.resolveMagnet(config.stall, { timeoutMs: 25000 }).catch(() => {})
  await sleep(100)
  console.log('TORRENT_OK')
  Bare.exit(0)
}

main().catch((err) => {
  console.error(err)
  Bare.exit(1)
})
