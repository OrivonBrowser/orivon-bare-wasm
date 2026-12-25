Bare.on('exit', (code) => console.log('exit', code))
Promise.resolve().then(() => Bare.exit(7)).catch(() => { console.log('never: rejected'); Bare.exit(1) })
