// A division after a property named as a keyword, inside brackets: a parser that looks ahead takes it for a regular expression, and must forget it did.
const f = new Function('o', 'return (o.default / 2)\n')
console.log(f({ default: 4 }), Buffer.from('text').toString('hex'))
console.log(require('./fixtures/divides')({ default: 9 }), Buffer.from('text').toString('hex'))
setTimeout(() => console.log((0, eval)('(({ in: 3 }).in / 3)\n'), Buffer.from('more').toString('hex')), 1)
