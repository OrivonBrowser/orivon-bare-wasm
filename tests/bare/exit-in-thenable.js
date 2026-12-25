// A thenable's then() runs in a job of its own.
Bare.on('exit', (code) => console.log('exit', code))
Promise.resolve({ then () { Bare.exit(11) } }).catch(() => { console.log('never: rejected'); Bare.exit(1) })
Promise.resolve().then(() => 0).then(() => console.log('never: a later job'))
