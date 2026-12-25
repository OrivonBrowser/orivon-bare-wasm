const big = []
for (let i = 0; i < 50; i++) big.push(Buffer.alloc(1 << 20, i))
console.log(big.reduce((sum, b) => sum + b[b.length - 1], 0))
let text = ''
for (let i = 0; i < 100000; i++) text += String.fromCharCode(97 + (i % 26))
console.log(text.length, JSON.parse(JSON.stringify({ text })).text === text)
