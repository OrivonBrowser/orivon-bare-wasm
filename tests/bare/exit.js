Bare.on('exit', (code) => console.log('exit', code, Bare.exitCode))
setTimeout(() => console.log('never'), 1000)
console.log('before')
Bare.exit(3)
