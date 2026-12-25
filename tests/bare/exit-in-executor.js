Bare.on('exit', (code) => console.log('exit', code))
new Promise(() => Bare.exit(8)).catch(() => { console.log('never: rejected'); Bare.exit(1) })
console.log('never: the next statement')
