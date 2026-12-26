// Run by Bare, native or bare.wasm: what an add-on's threads and sockets do around close and exit. soulseek and ubit (torrent-app.js does
// torrent's). Ends with Bare.exit while both libraries have work in flight: the program must end.
global.Buffer = require('bare-buffer')
const net = require('bare-net')
const assert = require('bare-assert')
const { Soulseek } = require('peartube-soulseek-bare')
const ubit = require('peartube-ubit-bare')

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms))
const listen = (handler) => new Promise((resolve) => { const server = net.createServer(handler); server.listen(0, '127.0.0.1', () => resolve(server)) })
const reachable = (port) => new Promise((resolve) => {
  const socket = net.createConnection({ host: '127.0.0.1', port }, () => { socket.destroy(); resolve(true) })
  socket.on('error', () => resolve(false))
})
// A public address that nothing answers at: a request to it stays in flight.
const silentPublic = 'http://1.1.1.1:81/video'

async function main () {
  // A server that takes the login and never answers.
  const held = []
  const server = await listen((socket) => { held.push(socket); socket.on('error', () => {}); socket.on('data', () => {}) })
  const { port } = server.address()

  const one = new Soulseek()
  const two = new Soulseek()
  const ports = [one.state().listen_port, two.state().listen_port]
  assert(ports[0] > 0 && ports[1] > 0 && ports[0] !== ports[1], `listen ports ${ports}`)
  assert(await reachable(ports[0]), 'the listener answers')
  const pending = [one.login('127.0.0.1', port, 'a', 'b'), two.login('127.0.0.1', port, 'c', 'd')]
  pending.forEach((each) => each.catch(() => {}))
  await sleep(300)
  one.close()
  one.close()
  two.close()
  await sleep(1500)
  assert(!(await reachable(ports[0])) && !(await reachable(ports[1])), 'a closed client still listens')
  console.log('ok soulseek: two clients, closed twice, listeners gone')

  for (let i = 0; i < 40; i++) new Soulseek().close()
  await sleep(500)
  console.log('ok soulseek: 40 clients made and closed')

  let cancelled = null
  const controller = { aborted: false, onabort: null }
  const download = ubit.download(silentPublic, '/tmp', { controller }).catch((err) => { cancelled = err })
  await sleep(300)
  controller.aborted = true
  if (controller.onabort) controller.onabort()
  await download
  assert(cancelled !== null, 'an aborted download resolved')
  console.log(`ok ubit: abort rejects (${cancelled.message})`)

  // Both libraries with work in flight at the end.
  const left = new Soulseek()
  left.login('127.0.0.1', port, 'e', 'f').catch(() => {})
  ubit.info(silentPublic).catch(() => {})
  await sleep(300)
  console.log('LIFECYCLE_OK')
  Bare.exit(0)
}

main().catch((err) => {
  console.error(err)
  Bare.exit(1)
})
