// relay.mjs <guest root>: runs ffmpeg or ffprobe for the stand-in (relay.c), a path of the guest's read below <guest root>. Prints its port.
import { spawnSync } from 'node:child_process'
import { createServer } from 'node:net'

const root = process.argv[2]
const server = createServer({ allowHalfOpen: true }, (socket) => {
  const chunks = []
  socket.on('data', (chunk) => chunks.push(chunk))
  socket.on('end', () => {
    const [name, ...args] = Buffer.concat(chunks).toString().split('\0').slice(0, -1)
    if (name !== 'ffmpeg' && name !== 'ffprobe') return socket.end('127 0 0\n')
    const ran = spawnSync(name, args.map((arg) => (arg.startsWith('/tmp/') ? root + arg : arg)), { maxBuffer: 1 << 26 })
    const out = ran.stdout ?? Buffer.alloc(0)
    const err = ran.stderr ?? Buffer.alloc(0)
    socket.end(Buffer.concat([Buffer.from(`${ran.status ?? 127} ${out.length} ${err.length}\n`), out, err]))
  })
})
server.listen(0, '127.0.0.1', () => console.log(server.address().port))
