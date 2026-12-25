// One end of a UDX stream over loopback: peer.js <write|read> <own port> <other's port> <bytes>. The bytes are one random megabyte over and over, made alike at
// both ends, and the reader compares every one of them. It prints the milliseconds from the first byte to the last.
const UDX = require('udx-native')
const [role, own, other, bytes] = Bare.argv.slice(2).map((word, i) => i === 0 ? word : Number(word))
const PIECE = 65536
const block = Buffer.alloc(1 << 20)
for (let i = 0, seed = 0x2545f491; i < block.length; i += 4) {
  seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5
  block.writeInt32LE(seed, i)
}
const socket = new UDX().createSocket()
socket.bind(own, '127.0.0.1')
const stream = socket.udx.createStream(role === 'write' ? 1 : 2)
stream.on('error', (error) => { console.error(error); Bare.exit(1) })
stream.connect(socket, role === 'write' ? 2 : 1, other, '127.0.0.1')

async function write () {
  for (let at = 0; at < bytes; at += PIECE) {
    const from = at % block.length
    if (!stream.write(block.subarray(from, from + Math.min(PIECE, bytes - at)))) await new Promise((resolve) => stream.once('drain', resolve))
  }
  stream.end()
}

function read () {
  let at = 0
  let start = 0
  stream.on('data', (data) => {
    if (at === 0) start = Date.now()
    for (let i = 0; i < data.length;) {
      const from = at % block.length
      const length = Math.min(data.length - i, block.length - from)
      if (data.compare(block, from, from + length, i, i + length) !== 0) throw new Error(`other bytes near ${at}`)
      i += length
      at += length
    }
    if (at === bytes) console.log('read', at, Date.now() - start)
  })
  stream.on('end', () => {
    if (at !== bytes) throw new Error(`${at} bytes came, of ${bytes}`)
    stream.end()
  })
}

stream.on('close', () => { socket.close().then(() => Bare.exit(0)) })
if (role === 'write') write()
else { read(); console.log('ready') }
