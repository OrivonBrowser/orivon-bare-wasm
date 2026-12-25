const a = { d: new Date(5), m: new Map([[1, { x: 1 }]]), b: new Uint8Array([1, 2]), e: new RangeError('r') }
a.self = a
const c = structuredClone(a)
console.log(c.self === c, c.d.getTime(), c.m.get(1).x, c.b, c.e.name, c.e.message)
const buffer = new ArrayBuffer(8)
const moved = structuredClone(buffer, { transfer: [buffer] })
console.log(buffer.byteLength, moved.byteLength)
