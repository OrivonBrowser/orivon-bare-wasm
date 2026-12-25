// A buffer whose memory was transferred away is empty to an add-on, and nothing is thrown.
const gone = Buffer.alloc(8, 1)
const view = new DataView(gone.buffer)
gone.buffer.transfer()

console.log(gone.length, gone.buffer.detached)
console.log('write', gone.write('ab'))
console.log('fill', gone.fill(2).length)
console.log('compare', Buffer.compare(gone, Buffer.alloc(0)))
console.log('text', JSON.stringify(gone.toString()))
console.log('after', view.buffer.byteLength, Buffer.from('ok').toString())
