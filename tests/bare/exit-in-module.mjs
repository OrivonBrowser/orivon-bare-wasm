import './fixtures/before.mjs'
Bare.on('exit', (code) => console.log('exit', code))
Bare.exit(6)
console.log('never: the next statement')
