const thread = new Bare.Thread('/in-memory.js', `
Bare.on('exit', (code) => console.log('exit of the thread', code))
Promise.resolve().then(() => console.log('a job queued before'))
Bare.exit(2)
console.log('never: after')`)
thread.join()
console.log('after the thread', Bare.exitCode)
