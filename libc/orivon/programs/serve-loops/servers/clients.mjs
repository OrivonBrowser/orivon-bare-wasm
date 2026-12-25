// clients.mjs <echo|http> <port>: 200 clients at once. Every one connects before any sends, so the server holds them all.
import { connect } from 'node:net'

const [kind, port] = process.argv.slice(2)
const CLIENTS = 200
const ROUNDS = 5

function open () {
  return new Promise((resolve, reject) => {
    const socket = connect({ port: Number(port), host: '127.0.0.1' }, () => resolve(socket))
    socket.once('error', reject)
  })
}

/** Sends `text` and waits until what came back holds `expected`. */
function ask (socket, text, expected) {
  return new Promise((resolve, reject) => {
    let got = ''
    const take = (data) => {
      got += data
      if (!got.includes(expected)) return
      socket.off('data', take)
      resolve()
    }
    socket.on('data', take)
    socket.once('error', reject)
    socket.once('close', () => reject(new Error(`closed after ${JSON.stringify(got)}`)))
    socket.write(text)
  })
}

const deadline = setTimeout(() => { console.log('clients: timed out'); process.exit(1) }, 60_000)
const sockets = await Promise.all(Array.from({ length: CLIENTS }, open))
for (let round = 0; round < ROUNDS; round++) {
  await Promise.all(sockets.map((socket, at) => {
    const word = `client-${at}-round-${round}`
    if (kind === 'echo') return ask(socket, `${word}\n`, `${word}\n`)
    return ask(socket, `GET /${word} HTTP/1.1\r\nHost: local\r\n\r\n`, `path=/${word}\n`)
  }))
}
const last = sockets.pop()
for (const socket of sockets) socket.destroy()
if (kind === 'echo') last.write('quit\n')
else last.write('GET /quit HTTP/1.1\r\nHost: local\r\nConnection: close\r\n\r\n')
last.on('data', () => {})
last.on('close', () => { clearTimeout(deadline); console.log(`clients: ${CLIENTS} held at once, ${CLIENTS * ROUNDS} answers right`) })
